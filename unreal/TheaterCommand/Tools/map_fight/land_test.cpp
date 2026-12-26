// Landings on every coast of the game's own maps, staged, moved, drawn and told by the game's own code
// (Campaign/CampaignLandings.cpp, CampaignFights.cpp), compiled against the stand-ins of Tools/true_armies: won, lost and
// unopposed, on armies that are seen, on troops nobody has seen and on empty shores, by armies of every kind and by those
// nobody had on the table. In every frame each boat lies in the water, whole; the destroyer off the beach too, clear of the boats,
// in the picture, her guns on those who hold it; everybody is in his boat, on its ramp or on dry land, and nobody jumps; who is told off marches on from where he stands; and at the end nothing is left behind.
// Usage: land_test [-Seed=1] [-TheaterWorld] [-Eye=1300] [-Every=1] [-Only=name of a province]
#include "fight_scene.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignRaids.h"
#include "Campaign/CampaignSounds.h"
#include "Campaign/MapLanding.h"

#include <chrono>

int32 Heard = 0;
void CampaignSounds::Play(const UObject*, const TCHAR*, float, float) { ++Heard; }
void CampaignSounds::PlayLater(const UObject*, const TCHAR*, float, float) { ++Heard; }

int main(int Words, char** Word)
{
	for (int K = 1; K < Words; ++K) { GCommandLine += std::string(Word[K]) + " "; }
	GCommandLine += "-TheaterTrueArmies -TheaterTrueFight -TheaterTrueShips ";
	GProjectDir = PROJECT;
	GContentDir = PROJECT "Content/";
	const double Eye = Asked("Eye=", 1300.0);
	const int32 Every = std::max(1, static_cast<int32>(Asked("Every=", 1.0)));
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
	FString Only;
	FParse::Value(FCommandLine::Get(), TEXT("Only="), Only);
	int32 Coasts = 0, Seen = 0, AtFlag = 0, StandsBy = 0, Boats = 0, Struck = 0, Men = 0, MostHeard = 0;
	std::vector<double> StageMs, MoveMs, Beaches, Stands, HandOver, Wides, Fastest;
	std::string Without;
	double MostLumps = 0.0, Farthest = 0.0;
	int64 InWater = 0;
	int32 Escorts = 0;
	std::string Unescorted;
	std::vector<double> Bearings, Offshore, Shots, Edges;
	World->Now = 100.0;
	for (int32 F = 0; F < Data.Regions.Num(); ++F)
	{
		const FCampaignRegion& To = Data.Regions[F];
		if (!Only.IsEmpty() ? To.Name != Only : F % Every != 0) { continue; }
		if (!IsCoast(*Map, To)) { continue; }
		++Coasts;
		AArmyPiece* Defends = nullptr;
		for (AArmyPiece* Piece : Map->Pieces) { if (Piece->GetRegionId() == To.Id) { Defends = Piece; } }
		AArmyPiece* Goes = nullptr;
		for (int32 Try = 0; Try < 50 && (!Goes || !Defends || Goes == Defends || Goes->GetNationTag() == Defends->GetNationTag()); ++Try) { Goes = Map->Pieces[Luck.RandHelper(Map->Pieces.Num())]; }
		FMapFightAsk Ask;
		Ask.Region = To.Id;
		Ask.bLanding = true;
		Ask.bWon = F % 3 != 1;
		Ask.bYielded = F % 9 == 5;
		Ask.Loss = Luck.FRandRange(0.0f, 0.4f);
		Ask.TheirLoss = Luck.FRandRange(0.0f, 0.4f);
		Ask.Skips = F % 5 == 4 ? 0.8 : 0.0;
		const bool bFresh = F % 7 == 6; // (nobody had seen them on the table)
		for (const FViewCorps& Unit : Goes->GetCorps())
		{
			Ask.Corps.Add(bFresh ? Unit.Id + 100000 : Unit.Id);
			if (bFresh) { FBattleUnit One; One.Nation = Unit.Nation; One.Kind = Unit.Kind; Ask.Attackers.Add(One); }
			if (Ask.bWon) { Ask.Onward.Add(Ask.Corps.Last()); }
		}
		const bool bHidden = F % 4 == 3 && Defends;
		if (bHidden) { Defends->SetActorHiddenInGame(true); }
		const std::string Here = std::string(*To.Name) + (Ask.bWon ? Ask.bYielded ? " unopposed" : " won" : " lost");
		Map->LastAskedFocus = Map->SurfacePoint(To.Center.X, To.Center.Y, 0.0);
		const auto Before0 = std::chrono::steady_clock::now();
		const bool bSeen = Map->StageFight(Ask);
		StageMs.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Before0).count());
		if (bHidden) { Defends->SetActorHiddenInGame(false); }
		if (!bSeen)
		{
			Check(Map->Fights.Num() == 0, "a landing that is not seen is kept", Here);
			Without += std::string(Without.empty() ? "" : ", ") + *To.Name;
			continue;
		}
		++Seen;
		TSharedPtr<FTheaterFight> Kept = Map->Fights.Last();
		FTheaterFight& Now = *Kept;
		const auto& Plan = Now.Plan;
		AtFlag += Now.Theirs.IsValid() ? 1 : 0;
		if (Defends && !bHidden && !Ask.bYielded && !Now.Theirs.IsValid() && Defends->GetNationTag() != Goes->GetNationTag())
		{
			const double Off = FVector::Dist2D(Now.Middle, Defends->GetRestLocation()) / Now.Columns[0].Metre;
			if (Off < 40.0) { ++StandsBy; if (Asked("Say=", 0.0) > 0.0) { std::printf("%s: %.0f m\n", *To.Name, Off); } }
		}
		Boats += static_cast<int32>(Plan.Boats.size());
		Men += Plan.Attackers;
		for (const auto& Boat : Plan.Boats) { Struck += Boat.HitAt >= 0.0 ? 1 : 0; }
		const FTheaterFight::FColumn& Column = Now.Columns[0];
		Stands.push_back(Column.Road.Long() / Column.Metre - Plan.Shore);
		Wides.push_back(Now.Wide);
		Check(!Map->IsFightDecided(), "a landing is decided as it begins", Here);
		Check(Plan.Boats.size() >= 3, "fewer than three boats", Here);
		const auto& Her = Plan.Escort;
		if (Her.bThere)
		{
			++Escorts;
			Bearings.push_back(std::fabs(Her.Bears));
			Offshore.push_back(Plan.Shore - Her.X);
			Shots.push_back(static_cast<double>(Her.Fires.size()));
			// (that her guns point at those who hold it, in the world)
			FVector At, Front, Side, Up;
			Map->EscortLies(Now, 0.0, false, At, Front, Side, Up);
			const double Points = std::atan2(Front.Y, Front.X) * 57.29578 + Her.Bears, Lies = std::atan2(Now.Stand.Y - At.Y, Now.Stand.X - At.X) * 57.29578;
			Check(std::fabs(std::remainder(Points - Lies, 360.0)) < 1.0, "her guns do not point at those who hold the beach", Here + ": " + std::to_string(Points) + " for " + std::to_string(Lies));
		}
		else { Unescorted += (Unescorted.empty() ? "" : ", ") + std::string(*To.Name); }
		double MostEdge = 0.0;
		bool bHerSeen = false;
		std::vector<FVector> Last(static_cast<size_t>(Now.Bodies.Num())), LastBoat(Plan.Boats.size());
		std::vector<bool> Was(static_cast<size_t>(Now.Bodies.Num()), false), WasBoat(Plan.Boats.size(), false);
		const double Began = World->Now, TellAt = F % 11 == 7 ? 1.2 : F % 11 == 8 ? 3.4 : 99.0;
		bool bTold = false;
		double ToldAt = -1.0, Fast = 0.0;
		Heard = 0;
		for (int32 Frame = 0; World->Now < Began + 40.0; ++Frame)
		{
			const double Step = World->Now < Began + 17.0 ? 1.0 / 30.0 : 0.25;
			World->Now += Step;
			const auto Clock = std::chrono::steady_clock::now();
			Map->UpdateFights();
			MoveMs.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Clock).count());
			if (Map->Fights.Num() == 0) { break; }
			if (!Now.bReady) { continue; }
			const double Time = World->Now - Now.Began;
			if (!bTold && (Map->IsFightDecided() || Time > TellAt))
			{
				bTold = true;
				ToldAt = World->Now;
				Check(TellAt < 50.0 || std::fabs(Time - Plan.HandsAt) < 0.06, "a landing is told at the wrong moment", Here + ": " + std::to_string(Time));
				TMap<int32, FVector> Before;
				TMap<int32, double> Faced;
				TSet<int32> FromFight;
				if (!bFresh) { for (const FViewCorps& Unit : Goes->GetCorps()) { Before.Add(Unit.Id, Goes->GetRestLocation()); Faced.Add(Unit.Id, 0.0); } }
				std::vector<FVector> Stood;
				for (int32 K = 0; K < Plan.Attackers; ++K) { const bool bOn = Now.Bodies[K].bShown && !(Plan.Figures[static_cast<size_t>(K)].HitAt >= 0.0 && Plan.Figures[static_cast<size_t>(K)].HitAt < Time); if (bOn) { Stood.push_back(Now.Bodies[K].At); } }
				Map->TellFights(Before, Faced, FromFight);
				for (const int32 Id : Ask.Corps)
				{
					Check(FromFight.Contains(Id) == Ask.bWon, "an army goes on from the beach that has not taken it, or the other way about", Here);
					if (Ask.bWon)
					{
						const FVector2D On = Map->WorldToMap(Before.FindRef(Id));
						Check(Map->GroundAt(On.X, On.Y) > 0.0f, "an army marches on from out in the water", Here);
					}
				}
				if (Ask.bWon && TellAt > 50.0 && !Stood.empty())
				{
					FVector Sum = FVector::ZeroVector;
					for (const FVector& One : Stood) { Sum += One; }
					HandOver.push_back(FVector::Dist2D(Sum / double(Stood.size()), Before.FindRef(Ask.Corps[0])) / Column.Metre);
				}
				FCampaignView After;
				if (Defends) { for (const FViewCorps& Unit : Defends->GetCorps()) { After.Corps.Add(Unit); After.Corps.Last().Region = To.Neighbors.Num() > 0 ? To.Neighbors[0] : To.Id; } }
				if (bFresh) { for (const int32 Id : Ask.Onward) { FViewCorps One; One.Id = Id; One.Region = To.Id; After.Corps.Add(One); } }
				TArray<FCorpsMove> Marches;
				Map->RetreatFromFights(After, Marches);
				const int32 Back = Ask.bWon && !Ask.bYielded && Defends && !bHidden && To.Neighbors.Num() > 0 && Now.bReady ? Defends->GetCorps().Num() : 0;
				Check(Marches.Num() == Back + (bFresh && Ask.bWon ? Ask.Onward.Num() : 0) || Defends == nullptr || Defends->GetNationTag() == Goes->GetNationTag(), "a beaten army does not go back, or one goes that was not beaten", Here + ": " + std::to_string(Marches.Num()) + " of " + std::to_string(Back));
			}
			// The boats: in the water from bow to stern.
			for (int32 K = 0; K < Now.Boats.Num(); ++K)
			{
				const FTheaterFight::FCraft& Craft = Now.Boats[K];
				const auto& Boat = Plan.Boats[static_cast<size_t>(K)];
				Check(Craft.Hull.Get() && Craft.Ramp.Get() && Craft.Hull.Get()->IsVisible() == Craft.bShown && Craft.Ramp.Get()->IsVisible() == Craft.bShown, "a boat is not seen as it should be", Here);
				if (!Craft.bShown) { WasBoat[static_cast<size_t>(K)] = false; continue; }
				const FVector Ahead = FVector(Craft.Front.X, Craft.Front.Y, 0.0).GetSafeNormal(), Right(-Ahead.Y, Ahead.X, 0.0);
				Check(Whole(Craft.At) && std::fabs(Craft.Front.Size() - 1.0) < 1e-6, "a boat is nowhere", Here);
				for (const double Along : { 0.0, 0.5, 1.0 })
				{
					for (const double Hand : { -0.45, 0.45 })
					{
						const FVector2D On = Map->WorldToMap(Craft.At - Ahead * (Along * Boat.Long() * Craft.Metre) + Right * (Hand * Boat.Beam() * Craft.Metre));
						Check(Map->GroundAt(On.X, On.Y) <= 0.0f, "a boat lies on the land", Here + " at " + std::to_string(Time) + ", " + std::to_string(Along) + " of its length back, " + std::to_string(Map->GroundAt(On.X, On.Y)));
					}
				}
				const FVector Bow = Craft.Hull.Get()->GetComponentTransform().GetLocation();
				Check(Bow.Equals(Map->BesideEye(Craft.At), 0.01), "a hull is not where its boat is", Here);
				if (WasBoat[static_cast<size_t>(K)] && Step < 0.1 && World->Now > ToldAt + 0.05) { Check(FVector::Dist2D(Craft.At, LastBoat[static_cast<size_t>(K)]) / Column.Metre / Step < 14.0, "a boat jumps", Here + " at " + std::to_string(Time)); }
				LastBoat[static_cast<size_t>(K)] = Craft.At;
				WasBoat[static_cast<size_t>(K)] = true;
			}
			// The destroyer: on open water, whole, clear of the boats and in the picture while it is told.
			if (Her.bThere)
			{
				UProceduralMeshComponent* Mesh = Now.Ship.Mesh.Get();
				Check(Mesh && Mesh->IsVisible() == Now.Ship.bShown && Now.Ship.Muzzles.Num() > 0, "the destroyer is not seen as she should be", Here);
				Check(Now.Ship.bShown == (Time >= TheaterMapFight::VeilGathers && Time < Her.Until), "the destroyer comes or goes too early, or stays", Here + " at " + std::to_string(Time));
				if (Now.Ship.bShown)
				{
					bHerSeen = true;
					FVector At, Front, Side, Up;
					Map->EscortLies(Now, Time, true, At, Front, Side, Up);
					const FVector Ahead = FVector(Front.X, Front.Y, 0.0).GetSafeNormal(), Right(-Ahead.Y, Ahead.X, 0.0);
					const double Metre = Now.Ship.Metre, Long = 0.5 * TheaterMapFight::EscortLong, Beam = 0.5 * TheaterMapFight::EscortBeam;
					Check(FVector::DotProduct(Side, Right) > 0.99 && Up.Z > 0.99, "the destroyer lies on her side", Here);
					for (double Along = -1.0; Along <= 1.0; Along += 0.125)
					{
						for (const double Hand : { -1.0, 1.0 })
						{
							const FVector2D On = Map->WorldToMap(At + Ahead * (Along * Long * Metre) + Right * (Hand * Beam * Metre));
							Check(Map->GroundAt(On.X, On.Y) <= 0.0f, "the destroyer is aground", Here + " at " + std::to_string(Time));
						}
					}
					for (int32 K = 0; K < Now.Boats.Num(); ++K)
					{
						const FTheaterFight::FCraft& Craft = Now.Boats[K];
						if (!Craft.bShown) { continue; }
						const FVector Way = FVector(Craft.Front.X, Craft.Front.Y, 0.0).GetSafeNormal();
						for (const double Back : { 0.0, 0.5, 1.0 })
						{
							const FVector Off = Craft.At - Way * (Back * Plan.Boats[static_cast<size_t>(K)].Long() * Craft.Metre) - At;
							Check(std::fabs(FVector::DotProduct(Off, Ahead)) > (Long + 1.0) * Metre || std::fabs(FVector::DotProduct(Off, Right)) > (Beam + 1.2) * Metre, "a boat runs into the destroyer", Here + " at " + std::to_string(Time));
						}
					}
					if (Time < Plan.HandsAt)
					{
						// (the eye as ACampaignPlayerController::EyeToFight sets it: 42 degrees across, wide screen)
						const double Zoom = FMath::Clamp(std::log(std::max(Now.Wide * 1.25 / 0.592, 800.0) / 750.0) / std::log(40.0), 0.12, 0.36), Far = 750.0 * std::pow(40.0, Zoom), Down = (40.0 + 34.0 * std::pow(Zoom, 0.85)) / 57.29578;
						for (const double Along : { -1.0, 1.0 })
						{
							const FVector Off = At + Ahead * (Along * Long * Metre) - Now.Middle;
							const double Deep = Far + Off.X * std::cos(Down), Across = std::fabs(Off.Y) / (0.3839 * Deep), Rises = Off.X * std::sin(Down) / (0.2159 * Deep);
							MostEdge = std::max(MostEdge, std::max(Across, std::fabs(Rises)));
							Check(Across < 1.0 && Rises < 0.95 && Rises > -0.86, "the destroyer is not in the picture", Here + " at " + std::to_string(Time) + ": " + std::to_string(Across) + " across, " + std::to_string(Rises) + " up");
						}
					}
				}
			}
			// Everybody: aboard, on the ramp, or on land.
			for (int32 K = 0; K < Now.Bodies.Num(); ++K)
			{
				const FTheaterFight::FBody& Body = Now.Bodies[K];
				const auto& One = Plan.Figures[static_cast<size_t>(K)];
				if (!Body.bShown) { Was[static_cast<size_t>(K)] = false; continue; }
				Check(Body.Mesh.Get() && Body.Mesh.Get()->IsVisible() && Whole(Body.At) && std::fabs(Body.Front.Size() - 1.0) < 1e-6 && std::fabs(Body.Up.Size() - 1.0) < 1e-6, "a figure is nowhere", Here);
				const FVector2D On = Map->WorldToMap(Body.At);
				const double Ground = Map->SurfacePoint(On.X, On.Y, 0.0).Z;
				const bool bWet = Map->GroundAt(On.X, On.Y) <= 0.0f, bDown = One.HitAt >= 0.0 && Time > One.HitAt;
				if (One.Boat >= 0)
				{
					const FTheaterFight::FCraft& Craft = Now.Boats[One.Boat];
					const auto& Boat = Plan.Boats[static_cast<size_t>(One.Boat)];
					const FVector Ahead = FVector(Craft.Front.X, Craft.Front.Y, 0.0).GetSafeNormal(), Right(-Ahead.Y, Ahead.X, 0.0), Off = Body.At - Craft.At;
					const double Along = FVector::DotProduct(Off, Ahead) / Craft.Metre, Beside = std::fabs(FVector::DotProduct(Off, Right)) / Craft.Metre;
					const bool bAboard = Craft.bShown && Along < 0.0 && Along > -Boat.Long() && Beside < 0.5 * Boat.Beam();
					if (bWet && !bDown && !bAboard) { ++InWater; Farthest = std::max(Farthest, Along); }
					if (bWet && !bDown && !bAboard && Along > 2.8) { Check(Body.At.Z < Craft.Sea, "a man walks on the water", Here + " at " + std::to_string(Time)); }
					if (bWet && !bDown) { Check(bAboard || Along < 22.0, "a man in the water, far from his boat", Here + " at " + std::to_string(Time) + ": " + std::to_string(Along) + " m before the bow, " + std::to_string(Beside) + " beside"); }
					if (bAboard && !bDown && Along < -1.0 && Time < Boat.Leaves) { Check(Body.At.Z > Craft.Sea + 0.2 * Body.Metre, "a man stands under the floor of his boat", Here); }
					if (!bWet && !bDown) { Check(Body.At.Z < Ground + 0.6 * Body.Metre && Body.At.Z > Ground - 0.7 * Body.Metre, "a man over the sand or in it", Here + " at " + std::to_string(Time) + ": " + std::to_string((Body.At.Z - Ground) / Body.Metre)); }
				}
				else if (!bDown && !Now.Theirs.IsValid())
				{
					Check(!bWet, "one of those who hold it stands in the water", Here + " at " + std::to_string(Time) + ": " + std::to_string(FVector::Dist2D(Body.At, Now.Stand) / Now.TheirMetre) + " m from their middle");
				}
				if (Was[static_cast<size_t>(K)] && Step < 0.1 && World->Now > ToldAt + 0.05)
				{
					const double Speed = FVector::Dist2D(Last[static_cast<size_t>(K)], Body.At) / (One.Column >= 0 ? Column.Metre : Now.TheirMetre) / Step;
					Fast = std::max(Fast, Speed);
					Check(Speed < 20.0, "a figure jumps", Here + ": " + std::to_string(Speed) + " m a second at " + std::to_string(Time));
				}
				Last[static_cast<size_t>(K)] = Body.At;
				Was[static_cast<size_t>(K)] = true;
			}
			// All that is drawn of it.
			double Lumps = 0.0;
			auto Sound = [&](const FVector& At, double Radius, double Alpha, const char* What) { Lumps += 1.0; Check(Whole(At) && std::isfinite(Radius) && Radius > 0.0 && Radius < 40.0 * U && Alpha >= 0.0 && Alpha <= 1.5, What, Here + ": " + std::to_string(Radius / U) + " units, " + std::to_string(Alpha)); };
			auto NewHeap = [&](const FVector& At) { Check(Whole(At), "a heap is nowhere", Here); };
			auto Lump = [&](const FVector& At, double Radius, const FLinearColor&, float Alpha, double, uint32) { Sound(At, Radius, Alpha, "a billow is nowhere"); };
			auto Tongue = [&](const FVector& At, double Broad, double High, double, int32, float Strength) { Sound(At, Broad + High, Strength, "a flame is nowhere"); };
			auto Blaze = [&](const FVector& At, int32, double Size, float Strength) { Lumps += 5.0; Sound(At, Size, Strength, "a fire is nowhere"); };
			auto Fume = [&](const FVector& At, int32, double Size, const TheaterMapSmoke::FPlume& Plume, float Strength, double, float) { Lumps += Plume.Count - 1; Sound(At, Size, Strength, "a smoke is nowhere"); };
			auto Light = [&](const FVector& At, double Radius, const FLinearColor&, float Strength) { Sound(At, Radius, Strength, "a light is nowhere"); };
			auto Shade = [&](const FVector& At, double Radius, float Alpha) { Sound(At, Radius, Alpha, "a shadow is nowhere"); };
			auto Streak = [&](const FVector& At, const FVector&, double Long, double Wide, const FLinearColor&, float Alpha) { Sound(At, Long + Wide, Alpha, "a streak is nowhere"); };
			FRaidBrush Brush{ NewHeap, Lump, Tongue, Blaze, Fume, Light, Shade, Streak, Streak };
			Brush.Now = World->Now;
			Brush.Distance = Eye;
			Brush.Focus = Map->BesideEye(Now.Middle);
			Brush.Downwind = FVector(0.25, 0.9, 0.0).GetSafeNormal();
			Map->DrawFights(Brush);
			MostLumps = std::max(MostLumps, Lumps);
		}
		Fastest.push_back(Fast);
		if (Her.bThere) { Edges.push_back(MostEdge); Check(bHerSeen, "the destroyer is never seen", Here); }
		Check(bTold, "a landing is never told", Here);
		Check(Map->Fights.Num() == 0, "a landing that is over is kept", Here);
		Map->EndFights();
		MostHeard = FMath::Max(MostHeard, Heard);
		Check(Heard <= 26, "a landing is a drum roll", Here + ": " + std::to_string(Heard) + " sounds");
		Check(Parts() == Bare, "something is left behind", Here + ": " + std::to_string(Parts() - Bare));
		for (AArmyPiece* Piece : Map->Pieces) { Check(!Piece->AreTroopsFighting(), "an army fights on", Here); Piece->TroopsToFight(false); }
	}
	std::printf("%d provinces with a coast; a landing seen on %d of them, %d at the flag of those who hold it, %d beside an army that only stands by; none on: %s\n", Coasts, Seen, AtFlag, StandsBy, Without.substr(0, 700).c_str());
	std::printf("%.1f boats and %.1f men and tanks each, %d boats struck; from the water to those who hold it %.0f, %.0f, %.0f metres (a tenth, half, nine tenths); ground %.0f to %.0f units wide\n", double(Boats) / std::max(Seen, 1), double(Men) / std::max(Seen, 1), Struck,
		Middle(Stands, 0.1), Middle(Stands, 0.5), Middle(Stands, 0.9), Middle(Wides, 0.0) / U, Middle(Wides, 1.0) / U);
	std::printf("a destroyer off %d of them, %.0f to %.0f metres off the beach (half under %.0f), her guns %.0f to %.0f degrees off her bows, %.0f shots (half of them), %.2f of the way to the picture's edge; none off: %s\n", Escorts, Middle(Offshore, 0.0),
		Middle(Offshore, 1.0), Middle(Offshore, 0.5), Middle(Bearings, 0.0), Middle(Bearings, 1.0), Middle(Shots, 0.5), Middle(Edges, 1.0), Unescorted.substr(0, 1200).c_str());
	std::printf("the fastest %.1f m a second (half the landings under %.1f); handed on to the march %.1f m from the middle of them, at most %.1f\n", Middle(Fastest, 1.0), Middle(Fastest, 0.5), Middle(HandOver, 0.5), Middle(HandOver, 1.0));
	std::printf("men and tanks were seen in the water %lld times, at most %.1f m from their boats\n", static_cast<long long>(InWater), Farthest);
	std::printf("set out in %.1f ms, at most %.1f; moved in %.2f ms; drawn with at most %.0f puffs; at most %d sounds\n", Middle(StageMs, 0.5), Middle(StageMs, 1.0), Middle(MoveMs, 0.5), MostLumps, MostHeard);
	for (const auto& [Fault, Many] : Said) { std::printf("  %d times %s\n", Many, Fault.c_str()); }
	Check(UProceduralMeshComponent::Refused == 0, "a mesh is to change without its points: the engine does nothing", std::to_string(UProceduralMeshComponent::Refused));
	std::printf("%lld checks, %lld faults\n", static_cast<long long>(Checks), static_cast<long long>(Faults));
	return Faults ? 1 : 0;
}
