// Attacks over the game's own map, staged, moved, drawn and told by the game's own code (Campaign/CampaignFights.cpp),
// compiled against the stand-ins of Tools/true_armies: from provinces all over the map into their neighbours, by armies of
// every kind, whole ones and some of their corps, won, lost and yielded, on armies that are seen, on troops nobody has seen,
// and on towns. In every frame everybody who is seen stands on dry ground and on its top, out of the houses, and nobody
// jumps; the flags go with those who fight; those who win are handed on to their march where they are, those who lose are
// home again; and nothing is left behind but what burns, and that goes out.
// Usage: fight_test [-Fights=160] [-Seed=1] [-TheaterWorld] [-Eye=2200]
#include "fight_scene.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignRaids.h"
#include "Campaign/CampaignSounds.h"

#include <chrono>

int32 Heard = 0;
void CampaignSounds::Play(const UObject*, const TCHAR*, float, float) { ++Heard; }
void CampaignSounds::PlayLater(const UObject*, const TCHAR*, float, float) { ++Heard; }

int main(int Words, char** Word)
{
	for (int K = 1; K < Words; ++K) { GCommandLine += std::string(Word[K]) + " "; }
	GCommandLine += "-TheaterTrueArmies -TheaterTrueFight ";
	GProjectDir = PROJECT;
	GContentDir = PROJECT "Content/";
	const double Eye = Asked("Eye=", 2200.0);
	ACampaignMapActor* Map = LayMap(Eye);
	if (!Map) { return 2; }
	UWorld* World = Map->W;
	const FCampaignMapData& Data = Map->Data;
	const double U = Map->UnitScale;
	auto Parts = [&]()
	{
		int32 Many = 0;
		for (const UActorComponent* Part : Map->Comps) { Many += Part->bGone ? 0 : 1; }
		return Many;
	};
	const int32 Bare = Parts();

	FRandomStream Luck(static_cast<int32>(Asked("Seed=", 1.0)));
	const int32 Wanted = static_cast<int32>(Asked("Fights=", 160.0));
	int32 SumHeard = 0, MostHeard = 0, WentBack = 0, Wrecks = 0, Swept = 0, Fallen = 0;
	long Camps = 0;
	int32 Staged = 0, Dropped = 0, Overseas = 0, WholeOnes = 0, Heads = 0, SeenTheirs = 0, Columns = 0, FramesToMake = 0;
	std::vector<double> Gaps, Wides, HandOver, Rough, MoveMs;
	double Figures = 0.0, Wet = 0.0, Housed = 0.0, Stood = 0.0, MostLumps = 0.0, SumLumps = 0.0, Frames = 0.0, Fastest = 0.0;
	World->Now = 100.0;
	for (int32 F = 0; F < Wanted; ++F)
	{
		// From a province into a neighbour's.
		const FCampaignRegion& To = Data.Regions[Luck.RandHelper(Data.Regions.Num())];
		if (To.Neighbors.Num() == 0) { continue; }
		AArmyPiece* Defends = nullptr;
		for (AArmyPiece* Piece : Map->Pieces) { if (Piece->GetRegionId() == To.Id) { Defends = Piece; } }
		FMapFightAsk Ask;
		Ask.Region = To.Id;
		Ask.bWon = F % 5 < 3;
		Ask.bYielded = F % 15 == 0;
		Ask.bTown = F % 6 == 5;
		Ask.Loss = Luck.FRandRange(0.0f, 0.3f);
		Ask.TheirLoss = Luck.FRandRange(0.0f, 0.4f);
		std::vector<AArmyPiece*> Went;
		const int32 Armies = 1 + (F % 4 == 0 ? Luck.RandHelper(3) : 0), FirstSide = Luck.RandHelper(To.Neighbors.Num());
		for (int32 K = 0; K < To.Neighbors.Num() && static_cast<int32>(Went.size()) < Armies; ++K)
		{
			const int32 From = To.Neighbors[(K + FirstSide) % To.Neighbors.Num()];
			for (AArmyPiece* Piece : Map->Pieces)
			{
				if (Piece->GetRegionId() != From) { continue; }
				Went.push_back(Piece);
				const TArray<FViewCorps>& All = Piece->GetCorps();
				for (int32 C = 0; C < All.Num(); ++C)
				{
					if (F % 3 == 1 && C > 0) { continue; } // (one corps of them only)
					Ask.Corps.Add(All[C].Id);
					Ask.Attackers.Append(UnitsOf({ All[C] }));
					if (Ask.bWon ? F % 10 != 2 : F % 10 == 4) { Ask.Onward.Add(All[C].Id); } // (one that has not got into the town lies before it)
				}
			}
		}
		if (Went.empty() || !Defends) { continue; }
		Ask.Defenders = UnitsOf(Defends->GetCorps());
		if (F % 7 == 3) { for (FBattleUnit& Unit : Ask.Defenders) { Unit.Nation = Data.Regions[To.Neighbors[0]].Owner; } } // (troops nobody has seen)
		const std::string Here = std::string(*Data.Regions[Went[0]->GetRegionId()].Name) + " to " + *To.Name + (Ask.bTown ? " (the town)" : "") + (Ask.bWon ? " won" : " lost");
		Map->LastAskedFocus = Map->SurfacePoint(To.Center.X, To.Center.Y, 0.0);
		++Staged;
		Map->TroopsFallen.Reset(); // (a new month)
		if (!Map->StageFight(Ask))
		{
			++Overseas;
			Check(Map->Fights.Num() == 0, "a fight that is not seen is kept", Here);
			continue;
		}
		Check(!Map->IsFightDecided(), "a fight is decided as it begins", Here);
		TSharedPtr<FTheaterFight> Kept = Map->Fights.Last();
		FTheaterFight& Now = *Kept;
		for (size_t C = 0; C < Now.Plan.Columns.size(); ++C)
		{
			const FTheaterFight::FColumn& Column = Now.Columns[static_cast<int32>(C)];
			Gaps.push_back(Column.Road.Long() / Column.Metre);
			(Column.bWhole ? WholeOnes : Heads) += 1;
			++Columns;
		}
		SeenTheirs += Now.Theirs.IsValid() ? 1 : 0;
		Figures += Now.Bodies.Num();
		Wides.push_back(Now.Wide);
		FVector MiddleSeen;
		double WideSeen = 0.0;
		Check(Map->FightSeen(MiddleSeen, WideSeen) && Whole(MiddleSeen) && WideSeen > 10.0 && WideSeen < 3000.0, "nothing for the eye", Here + " " + std::to_string(WideSeen));

		std::vector<FVector> Last(static_cast<size_t>(Now.Bodies.Num()));
		std::vector<bool> Was(static_cast<size_t>(Now.Bodies.Num()), false);
		struct FBillow { FVector At; double Radius; float Alpha; double Worn; uint32 Which; };
		std::vector<FBillow> Billows, BillowsWere, Risen; // (Risen: a fire's smoke as it was half a second ago)
		double RisenAt = -1e9;
		const double TellAt = F % 8 == 7 ? 2.0 : F % 16 == 1 ? 0.02 : 99.0; // (some are told early, as by a key; a few before there is anybody)
		bool bTold = false, bWentBack = false, bCleared = false;
		const double Began = World->Now;
		Heard = 0;
		double ReadyAt = -1.0, ToldLast = -1.0; // (told early, the battle is wound on to its end)
		for (int32 Frame = 0; World->Now < Began + 36.0; ++Frame)
		{
			const double Step = World->Now < Began + 11.0 ? 1.0 / 30.0 : 0.25;
			World->Now += Step;
			const auto Clock = std::chrono::steady_clock::now();
			Map->UpdateFights();
			MoveMs.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Clock).count());
			if (Map->Fights.Num() == 0) { break; }
			if (Now.bReady && ReadyAt < 0.0) { ReadyAt = World->Now; FramesToMake += Frame; }
			if (!Now.bReady && !bTold)
			{
				for (const auto& Body : Now.Bodies) { Check(!Body.Mesh.Get() || !Body.Mesh.Get()->IsVisible(), "a figure is seen before all are there", Here); }
			}
			if (!bTold && (Map->IsFightDecided() || World->Now > Began + TellAt))
			{
				bTold = true;
				ToldLast = World->Now;
				TMap<int32, FVector> Before;
				TMap<int32, double> Faced;
				TSet<int32> FromFight;
				for (AArmyPiece* Piece : Went)
				{
					for (const FViewCorps& Unit : Piece->GetCorps()) { Before.Add(Unit.Id, Piece->GetRestLocation()); Faced.Add(Unit.Id, 0.0); }
				}
				const bool bWasReady = Now.bReady;
				const double Time = World->Now - Now.Began;
				const bool bTheirsSeen = Now.Theirs.IsValid();
				auto Standing = [&Map](const AArmyPiece* Piece) { FTroopsLent There; return Map->LendTroops(Piece, TArray<int32>(), There) ? static_cast<int>(There.Army.Things.size()) : 0; };
				std::vector<int> Stood0;
				for (const AArmyPiece* Piece : Went) { Stood0.push_back(Standing(Piece)); }
				const int Theirs0 = Standing(Defends);
				Map->TellFights(Before, Faced, FromFight);
				// What was hit is missing from its army for the rest of the month, and nothing else is.
				auto HitOf = [&](int32 C, double By) { int Many = 0; for (const auto& One : Now.Plan.Figures) { Many += One.Column == C && One.HitAt >= 0.0 && One.HitAt <= By ? 1 : 0; } return Many; };
				for (int32 C = 0; bWasReady && C < Now.Columns.Num(); ++C)
				{
					for (size_t W = 0; W < Went.size(); ++W)
					{
						if (!Now.Columns[C].bWhole || Now.Columns[C].Corps.Num() == 0 || !Went[W]->GetCorps().ContainsByPredicate([&](const FViewCorps& Unit) { return Unit.Id == Now.Columns[C].Corps[0]; })) { continue; }
						const int Hit = HitOf(C, Now.Plan.bWon ? World->Now - Now.Began : 1e6), Left = Standing(Went[W]);
						Check(Left == std::max(Stood0[W] - Hit, std::min(Stood0[W], 3)), "what was hit still stands with its army, or more is missing than was hit", Here + ": " + std::to_string(Stood0[W]) + " less " + std::to_string(Hit) + " is " + std::to_string(Left));
						Fallen += Stood0[W] - Left;
					}
				}
				if (bWasReady && bTheirsSeen)
				{
					const int Hit = HitOf(-1, Now.Plan.bWon ? World->Now - Now.Began : 1e6), Left = Standing(Defends);
					Check(Left == std::max(Theirs0 - Hit, std::min(Theirs0, 3)), "what was hit still stands with the beaten, or more is missing than was hit", Here + ": " + std::to_string(Theirs0) + " less " + std::to_string(Hit) + " is " + std::to_string(Left));
					Fallen += Theirs0 - Left;
				}
				{
					// Those who were beaten stand in the next province afterwards, or are no more.
					const bool bGoBack = F % 4 != 2;
					FCampaignView After;
					for (const FViewCorps& Unit : Defends->GetCorps()) { if (bGoBack) { After.Corps.Add(Unit); After.Corps.Last().Region = To.Neighbors[0]; } }
					TArray<FCorpsMove> Marches;
					Map->RetreatFromFights(After, Marches);
					bWentBack = bTheirsSeen && bWasReady && Ask.bWon && bGoBack;
					Check(Marches.Num() == (bWentBack ? Defends->GetCorps().Num() : 0), "a beaten army does not go back, or one goes that was not beaten", Here);
					WentBack += bWentBack ? 1 : 0;
					Marches.Reset();
					Map->RetreatFromFights(After, Marches);
					Check(Marches.Num() == 0, "a beaten army is sent back twice", Here);
				}
				Check(Map->IsFightDecided(), "a fight that is told is still awaited", Here);
				if (!bWasReady) { Check(Now.Bodies.Num() == 0 && FromFight.Num() == 0, "a fight that nobody has seen moves an army", Here); }
				for (int32 C = 0; bWasReady && C < Now.Columns.Num(); ++C)
				{
					const FTheaterFight::FColumn& Column = Now.Columns[C];
					const bool bOnward = Now.Plan.Columns[static_cast<size_t>(C)].bOnward;
					for (const int32 Id : Column.Corps) { Check(FromFight.Contains(Id) == (bOnward || Column.bLies), "an army marches on that does not, or the other way about", Here); }
					if (!bOnward) { continue; }
					// How far each of them stands from where his march begins.
					const double Turn = FMath::DegreesToRadians(Faced.FindRef(Column.Corps[0])), Metre = Column.Metre * TheaterMapArmies::Grown(Eye, Column.Most);
					const FVector From = Before.FindRef(Column.Corps[0]);
					double Sum = 0.0, Many = 0.0;
					for (int32 K = 0; K < Now.Bodies.Num(); ++K)
					{
						const auto& One = Now.Plan.Figures[static_cast<size_t>(K)];
						if (One.Column != C || (One.HitAt >= 0.0 && One.HitAt < Time)) { continue; }
						const FVector Stands = From + FVector(FMath::Cos(Turn) * One.X - FMath::Sin(Turn) * One.Y, FMath::Sin(Turn) * One.X + FMath::Cos(Turn) * One.Y, 0.0) * Metre;
						Sum += FVector::Dist2D(Stands, Now.Bodies[K].At) / Metre;
						Many += 1.0;
					}
					if (Many > 0.0 && TellAt > 50.0) { HandOver.push_back(Sum / Many); }
				}
			}
			if (!Now.bReady) { continue; }
			const double Time = World->Now - Now.Began;
			for (int32 K = 0; K < Now.Bodies.Num(); ++K)
			{
				const FTheaterFight::FBody& Body = Now.Bodies[K];
				const auto& One = Now.Plan.Figures[static_cast<size_t>(K)];
				Check(Body.Mesh.Get() != nullptr, "a figure without a model", Here + " " + std::to_string(static_cast<int>(One.What)));
				if (!Body.Mesh.Get()) { continue; }
				Check(Body.Mesh.Get()->IsVisible() == Body.bShown, "a figure is not seen as it should be", Here);
				if (!Body.bShown) { Was[static_cast<size_t>(K)] = false; continue; }
				Check(!bWentBack || World->Now <= ToldLast || One.Column >= 0 || (One.HitAt >= 0.0 && One.HitAt <= Now.TheyLeftAt), "one of those who have gone back is still there", Here);
				Check(Whole(Body.At) && Whole(Body.Front) && Whole(Body.Up) && Body.Metre > 1.0 && Body.Metre < 40.0, "a figure is nowhere", Here);
				Check(std::fabs(Body.Front.Size() - 1.0) < 1e-6 && std::fabs(Body.Up.Size() - 1.0) < 1e-6 && std::fabs(FVector::DotProduct(Body.Front, Body.Up)) < 1e-6, "a figure is bent", Here);
				const FTransform& Stands = Body.Mesh.Get()->GetComponentTransform();
				Check(Stands.GetLocation().Equals(Map->BesideEye(Body.At), 0.01) && FVector::DotProduct(Stands.GetRotation().RotateVector(-FVector::ForwardVector), Body.Front) > 0.9999, "a model is not where its figure is", Here);
				const FVector2D On = Map->WorldToMap(Body.At);
				const double Ground = Map->SurfacePoint(On.X, On.Y, 0.0).Z;
				Check(Body.At.Z < Ground + 0.4 * Body.Metre && Body.At.Z > Ground - (One.HitAt >= 0.0 && (Time > One.HitAt + 20.0 || Time > Body.SweptAt) ? 3.0 : 0.05) * Body.Metre, "a figure over the ground or in it", Here + " " + std::to_string((Body.At.Z - Ground) / Body.Metre));
				Stood += 1.0;
				Wet += Map->GroundAt(On.X, On.Y) <= 0.0f ? 1.0 : 0.0;
				for (const int32 Near : { To.Id, Went[0]->GetRegionId() })
				{
					const FVector2D& Town = Data.Regions[Near].Center;
					Housed += FVector2D::Distance(FVector2D(Data.bFar ? Map->NearX(On.X, Town.X) : On.X, On.Y), Town) < Map->TownRadius(Near) - 0.5 ? 1.0 : 0.0;
				}
				if (Was[static_cast<size_t>(K)] && Step < 0.1)
				{
					const double Speed = FVector::Dist2D(Last[static_cast<size_t>(K)], Body.At) / Body.Metre / Step;
					if (World->Now > ToldLast + 0.05) { Fastest = std::max(Fastest, Speed); }
					if (One.HitAt >= 0.0 && Time > One.HitAt + 3.0 && World->Now > ToldLast + 0.05) { Check(Speed < 0.3, "what was hit does not lie still", Here + ": " + std::to_string(Speed) + " m a second at " + std::to_string(Time)); }
					if (World->Now > ToldLast + 0.05) { Check(Speed < 135.0, "a figure jumps", Here + ": " + std::to_string(Speed) + " m a second at " + std::to_string(Time)); }
				}
				Last[static_cast<size_t>(K)] = Body.At;
				Was[static_cast<size_t>(K)] = true;
			}
			// What they left standing is there as long as they are away, and never twice.
			for (const FTheaterFight::FLeft& Stays : Now.LeftBehind)
			{
				const AArmyPiece* Piece = Stays.Column >= 0 ? Now.Columns[Stays.Column].Piece.Get() : Now.Theirs.Get();
				const bool bSmoked = Stays.GoneAt < 1e8;
				Check(Stays.Mesh.Get() && (Stays.Mesh.Get()->IsVisible() == (bSmoked ? Time < Stays.GoneAt + TheaterMapFight::VeilGathers : Piece && Piece->AreTroopsFighting()) || World->Now <= ToldLast), "a camp is gone while its army fights, or stands twice", Here + " at " + std::to_string(Time));
				Camps += Frame == 0 ? 0 : Stays.Mesh.Get() && Stays.Mesh.Get()->IsVisible() ? 1 : 0;
			}
			// Nothing that was hit lies under those who stand there once the winners have come, or the beaten attackers have gone.
			FTroopsLent Stands;
			if (bTold && Now.bSwept && !bCleared && Map->LendTroops(Defends, TArray<int32>(), Stands))
			{
				bool bLast = true;
				for (const FTheaterFight::FBody& Body : Now.Bodies) { bLast = bLast && (Body.SweptAt > 1e8 || Time > Body.SweptAt + 1.0); }
				if (bLast)
				{
					bCleared = true;
					const double Turn = FMath::DegreesToRadians(Stands.Bearing), Metre = Stands.Metre * TheaterMapArmies::Grown(Eye, Stands.Most);
					for (int32 K = 0; K < Now.Bodies.Num(); ++K)
					{
						const auto What = Now.Plan.Figures[static_cast<size_t>(K)].What;
						const FTheaterFight::FBody& Body = Now.Bodies[K];
						const double HitAt = Now.Plan.Figures[static_cast<size_t>(K)].HitAt;
						if (HitAt < 0.0 || HitAt > Time) { continue; }
						if (TheaterMapFight::IsVehicle(What)) { Wrecks += 1; Swept += Body.SweptAt < 1e8; }
						if (!Body.bShown || !TheaterMapFight::IsVehicle(What)) { continue; }
						for (const auto& Thing : Stands.Army.Things)
						{
							const FVector There = Defends->GetRestLocation() + FVector(FMath::Cos(Turn) * Thing.X - FMath::Sin(Turn) * Thing.Y, FMath::Sin(Turn) * Thing.X + FMath::Cos(Turn) * Thing.Y, 0.0) * Metre;
							if (TheaterMapFight::IsVehicle(Thing.What)) { Check(FVector::Dist2D(Map->BesideEye(There), Map->BesideEye(Body.At)) > 4.5 * Metre, "a wreck lies under a tank that has come to stand there", Here); }
						}
					}
				}
			}
			for (int32 C = 0; C < Now.Columns.Num(); ++C)
			{
				const FTheaterFight::FColumn& Column = Now.Columns[C];
				const AArmyPiece* Piece = Column.Piece.Get();
				if (!Piece || !Column.bWhole) { continue; }
				Check(Piece->AreTroopsFighting() == (Time < TheaterMapFight::Home), "an army stands at home while it fights, or fights when it is home", Here + " at " + std::to_string(Time));
				if (!Piece->AreTroopsFighting()) { Check(FVector::Dist2D(Piece->GetActorLocation(), Piece->GetRestLocation()) < 0.5, "a flag is not home again", Here); }
			}
			// All that is drawn of it.
			double Lumps = 0.0, Heaps = 0.0;
			auto Sound = [&](const FVector& At, double Radius, double Alpha, const char* What)
			{
				Check(Whole(At) && std::isfinite(Radius) && Radius > 0.0 && Radius < 40.0 * U && Alpha >= 0.0 && Alpha <= 1.5, What, Here + ": " + std::to_string(Radius / U) + " units, " + std::to_string(Alpha));
			};
			auto NewHeap = [&](const FVector& At) { Heaps += 1.0; Check(Whole(At), "a heap is nowhere", Here); };
			auto Lump = [&](const FVector& At, double Radius, const FLinearColor& Ink, float Alpha, double Worn, uint32 Which) { Lumps += 1.0; Billows.push_back({ At, Radius, Alpha, Worn, Which }); Sound(At, Radius, Alpha, "a billow is nowhere"); Check(Heaps > 0.0 && Ink.R >= 0.0f && Worn >= 0.0 && Worn <= 1.0, "a billow of no colour or of no heap", Here); };
			auto Tongue = [&](const FVector& At, double Broad, double High, double, int32, float Strength) { Sound(At, Broad + High, Strength, "a flame is nowhere"); };
			auto Blaze = [&](const FVector& At, int32, double Size, float Strength) { Lumps += 6.0; Sound(At, Size, Strength, "a fire is nowhere"); };
			auto Fume = [&](const FVector& At, int32 Seed, double Size, const TheaterMapSmoke::FPlume& Plume, float Strength, double Reached, float)
			{
				Lumps += Plume.Count;
				Sound(At, Size, Strength, "a smoke is nowhere");
				Check(Reached >= 0.0 && Plume.Out >= 0.0, "a smoke that sinks", Here);
				// (puff by puff, as the map's own lambda draws it: none may be gone from one frame to the next)
				TheaterMapSmoke::FPlume Of = Plume;
				Of.Big = Size;
				Of.Seed = static_cast<uint32>(Seed) * 2u + 1u;
				Of.Dense = FMath::Min(Of.Dense * Strength, 1.0f);
				TheaterMapSmoke::Plume(Of, World->Now, [&](double High, double Along, double Sway, double Half, double, int32 Cell, const float (&)[3], float Alpha)
				{
					if (High < Reached) { Billows.push_back({ At + FVector(Along, Sway, High), Half, Alpha * static_cast<float>(1.0 - FMath::SmoothStep(0.72 * Reached, Reached, High)), 1.0, Of.Seed * 64u + static_cast<uint32>(Cell) }); }
				});
			};
			auto Light = [&](const FVector& At, double Radius, const FLinearColor&, float Strength) { Lumps += 1.0; Sound(At, Radius, Strength, "a light is nowhere"); };
			auto Shade = [&](const FVector& At, double Radius, float Alpha) { Sound(At, Radius, Alpha, "a shadow is nowhere"); };
			auto Streak = [&](const FVector& At, const FVector& Along, double Long, double Wide, const FLinearColor&, float Alpha) { Lumps += 1.0; Sound(At, Long + Wide, Alpha, "a streak is nowhere"); Check(std::fabs(Along.Size() - 1.0) < 1e-3, "a streak that points nowhere", Here); };
			FRaidBrush Brush{ NewHeap, Lump, Tongue, Blaze, Fume, Light, Shade, Streak, Streak };
			Brush.Now = World->Now;
			Brush.Distance = Eye;
			Brush.Focus = Map->BesideEye(Now.Middle);
			Brush.Downwind = FVector(0.25, 0.9, 0.0).GetSafeNormal();
			Map->DrawFights(Brush);
			MostLumps = std::max(MostLumps, Lumps);
			if (Time < 9.0) { SumLumps += Lumps; Frames += 1.0; }
			// (smoke stays where it stands and thins: none of it is gone, or elsewhere, from one frame to the next)
			for (const FBillow& Old : Step < 0.05 && (TellAt > 50.0 || World->Now > ToldLast + 0.05) ? BillowsWere : std::vector<FBillow>())
			{
				if (Old.Alpha < 0.25f || Old.Worn < 0.47) { continue; } // (the flash and the fire are gone in no time, as they should be)
				bool bStill = false;
				for (const FBillow& One : Billows) { bStill = bStill || (One.Which == Old.Which && One.Alpha > Old.Alpha - 0.15f && FVector::Dist(One.At, Old.At) < 0.5 * Old.Radius); }
				Check(bStill, "a billow is gone from one frame to the next", Here + " at " + std::to_string(Time) + ": " + std::to_string(Old.Alpha) + " worn " + std::to_string(Old.Worn) + ", the result told at " + std::to_string(ToldLast - Now.Began));
			}
			// (and the smoke of a fire drifts off when the fire is put out: half a second takes at most half of it; a young puff climbs by one and a half times its size in that)
			if (World->Now >= RisenAt + 0.5)
			{
				for (const FBillow& Old : World->Now < RisenAt + 0.6 ? Risen : std::vector<FBillow>())
				{
					float Left = 0.0f;
					for (const FBillow& One : Billows) { if (One.Which == Old.Which && FVector::Dist(One.At, Old.At) < 2.5 * Old.Radius) { Left = std::max(Left, One.Alpha); } }
					Check(Left > 0.5f * Old.Alpha, "a fire's smoke is gone in half a second", Here + " at " + std::to_string(Time) + ": " + std::to_string(Old.Alpha) + " to " + std::to_string(Left));
				}
				Risen.clear();
				RisenAt = World->Now;
				for (const FBillow& One : Billows) { if (One.Worn == 1.0 && One.Alpha > 0.35f) { Risen.push_back(One); } }
			}
			BillowsWere.swap(Billows);
			Billows.clear();
		}
		Check(Map->Fights.Num() == 0, "a fight that is over is kept", Here);
		SumHeard += Heard;
		MostHeard = FMath::Max(MostHeard, Heard);
		Check(Heard <= 24, "a fight is a drum roll", Here + ": " + std::to_string(Heard) + " sounds");
		Check(Parts() == Bare, "something is left behind", Here + ": " + std::to_string(Parts() - Bare));
		for (AArmyPiece* Piece : Map->Pieces)
		{
			if (Piece->AreTroopsFighting()) { Check(false, "an army fights on", Here); }
			Piece->TroopsToFight(false);
		}
		++Dropped;
	}
	std::printf("%d attacks, %d of them seen, %d over water; %d columns (%d whole armies, %d told off), %d on an army that is seen; %.1f figures each\n", Staged, Dropped, Overseas, Columns, WholeOnes, Heads, SeenTheirs, Figures / std::max(Dropped, 1));
	std::printf("what they left standing was seen in %ld frames\n", Camps);
	std::printf("%d beaten armies went back from where they stood; %d of %d wrecks cleared away for those who come to stand there; %d missing from their armies afterwards\n", WentBack, Swept, Wrecks, Fallen);
	std::printf("from flag to flag %.0f, %.0f, %.0f, %.0f, %.0f metres (a tenth, a quarter, half, three quarters, nine tenths); ground %.0f, %.0f, %.0f units wide\n", Middle(Gaps, 0.1), Middle(Gaps, 0.25), Middle(Gaps, 0.5), Middle(Gaps, 0.75), Middle(Gaps, 0.9), Middle(Wides, 0.1), Middle(Wides, 0.5), Middle(Wides, 0.9));
	std::printf("the fastest %.1f m a second; handed on to the march %.1f m from its place, at most %.1f\n", Fastest, Middle(HandOver, 0.5), Middle(HandOver, 1.0));
	std::printf("in the water %.2f%% of the time, among houses %.2f%%\n", 100.0 * Wet / std::max(Stood, 1.0), 100.0 * Housed / std::max(Stood, 1.0));
	std::printf("drawn: %.0f puffs and flames a frame, at most %.0f; made in %.1f frames; moved in %.2f ms, at most %.1f; %.1f sounds each, at most %d\n", SumLumps / std::max(Frames, 1.0), MostLumps, double(FramesToMake) / std::max(Dropped, 1), Middle(MoveMs, 0.5), Middle(MoveMs, 0.999), double(SumHeard) / std::max(Dropped, 1), MostHeard);
	std::printf("%lld checks, %lld faults\n", static_cast<long long>(Checks), static_cast<long long>(Faults));
	return Faults ? 1 : 0;
}
