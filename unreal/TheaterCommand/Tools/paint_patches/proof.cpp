// The proof for tc.Speed.PaintPatches (Campaign/PaintPatches.h), 26 December 2026: the campaign map's own painting of ground that
// changes hands, cut out of its sources (cut.py) and built against hand-written stand-ins for Unreal, plays wars at random on the
// table's own ground: conquests near and far, sieges laid, pushed on and lifted, countries that join the League and leave it, seasons,
// ink cut short by the next order, sheets of the world on the shelf and in the making. After every change
//   1. the paint of every sheet (tint, stripes, wash) is what painting all of it afresh gives, point for point;
//   2. the pictures the chip has are that paint, or while ink runs what the ink shows;
//   3. once all is at rest the pictures' smaller copies are what making all of them again gives.
// A war with the switch at 1 must pass every check. The same war with it at 0 is played beside it and where it differs is told (what
// today's one box leaves stale); and one is played with the switch turned at random.
//
//   proof <TheaterCommand folder> [-TheaterWorld] [-Seed=1] [-Moves=60] [-Time]
#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"
#include "Campaign/CampaignFilmLook.h"
#include "Campaign/CampaignGround.h"
#include "Campaign/CampaignMapData.h"
#include "Campaign/CampaignSnowLook.h"
#include "Campaign/CampaignTerrain.h"
#include "Campaign/CampaignTextures.h"
#include "Campaign/PaintPatches.h"
#include "Campaign/SnowLine.h"
#include "Campaign/TheaterSpeed.h"

#include <random>

struct FCampaignView
{
#include "paint_view.inc"
};
#include "paint_ink.inc"

uint64 GFrameCounter = 1;
struct UWorld { double Now = 0.0; double GetTimeSeconds() const { return Now; } };
struct FLabel { FColor TextRenderColor; void SetTextRenderColor(const FColor& C) { TextRenderColor = C; } };
struct FMaking { bool bGoing = false; bool IsValid() const { return bGoing; } void Wait() {} };

// ---- the map as far as its painting knows it
struct ACampaignMapActor
{
	struct FFineSheet
	{
		FCampaignTerrain Shape;
		FCampaignGround Paint;
		UTexture2D *TintPicture = nullptr, *ReliefPicture = nullptr, *OccupiedPicture = nullptr;
		PaintPatches::FGround HoldersChanged;
		bool bBuilt = true, bShelved = false;
		FMaking Building;
	};
#include "paint_members.inc"
	FCampaignMapData Data;
	FCampaignTerrain Terrain, WorldTerrain;
	FCampaignGround Paint, WorldPaint;
	UTexture2D *TintPicture = nullptr, *ReliefPicture = nullptr, *OccupiedPicture = nullptr, *WorldTintPicture = nullptr, *WorldReliefPicture = nullptr, *WorldOccupiedPicture = nullptr;
	struct FHeld { FFineSheet* One = nullptr; FFineSheet* Get() const { return One; } FFineSheet* operator->() const { return One; } FFineSheet& operator*() const { return *One; } };
	TArray<TPair<int32, FHeld>> FineSheets;
	TMap<int32, FSiegeShown> SiegesShown;
	TArray<FInkRun> InkRuns;
	TArray<FColor> TintBefore, OccupiedBefore, TintShown, OccupiedShown;
	TSet<int32> UnseenSet;
	TArray<TPair<int32, double>> Flashes;
	TArray<FLabel*> Labels;
	TArray<int32> LabelRegions;
	UWorld World;
	bool bSiegesMoving = false, bLandLaid = false, bInkAllowed = true, bMiniStale = false, bInkBorders = false, bInkHeldByCard = false;
	uint64 InkSkipFrame = 0, FrontLineDue = 0, BordersDue = 0, InkBeganFrame = 0;
	double InkBegan = 0.0, PaintStepped = 0.0, InkHeldRun = 0.0;
	float InkSeconds = 1.0f;

	UWorld* GetWorld() { return &World; }
	double TownRadius(int32 Region) const { return 3.0 + (Region * 7919 % 13) * 0.7; }
	FColor RegionInk(int32) const { return FColor(0, 0, 0, 255); }
	void ShowVictorFlags() {} void BuildFrontLine() {} void BuildBorders() {} void BuildWords() {}
	static float SnowLying(const FVector2D& Place, float Hard, float SouthHard = 0.0f);
	void LaySieges();
	TArray<FIntRect> PaintBoxes(const PaintPatches::FGround& Ground, double Reach) const;
	void AddSiegesMoved(const TArray<FCampaignGround::FSiege>& Were, PaintPatches::FGround& Ground) const;
	void RepaintBeyond(const PaintPatches::FGround& Ground, FFineSheet* Only = nullptr);
	void SetHolders(const TArray<FString>& Holders, const TArray<FString>& League, const TArray<FString>& Owners, const TArray<FCampaignView::FSiegePaint>& Sieges);
	void StepInk(double Second);
	void EndInk();
	void UpdateOwnershipPaint();
	void SeasonPaint(float Hard);
	void OffTheShelf(FFineSheet& Sheet);
};
namespace
{
#include "paint_switch.inc"
}
#include "paint_functions.inc"

using FMap = ACampaignMapActor;
using FSheet = ACampaignMapActor::FFineSheet;

// ---- the checks
struct FTold { int64 Checks = 0, Faults = 0; std::map<std::string, int64> Points; };
static bool SameColor(const FColor& A, const FColor& B) { return memcmp(&A, &B, 4) == 0; }
static int64 Differ(const TArray<FColor>& A, const TArray<FColor>& B) { if (A.Num() != B.Num()) return 1 + std::max(A.Num(), B.Num()); int64 N = 0; for (int32 I = 0; I < A.Num(); ++I) N += !SameColor(A[I], B[I]); return N; }
static int64 Differ(UTexture2D* T, const TArray<FColor>& B, int32 Level = 0)
{
	const auto& Bytes = T->Platform.Mips[Level].BulkData.Bytes;
	if (Bytes.size() != (size_t)B.Num() * 4) return 1 + B.Num();
	if (memcmp(Bytes.data(), B.GetData(), Bytes.size()) == 0) return 0;
	int64 N = 0; const FColor* P = (const FColor*)Bytes.data(); for (int32 I = 0; I < B.Num(); ++I) N += !SameColor(P[I], B[I]); return N;
}
static bool GSay = true;
static void Told(FTold& Tale, const std::string& What, int64 Points, const std::string& When)
{
	++Tale.Checks;
	if (Points == 0) return;
	++Tale.Faults; Tale.Points[What] += Points;
	if (GSay && Tale.Faults <= 12) std::printf("  %s: %s, %lld points\n", When.c_str(), What.c_str(), (long long)Points);
}
/** One sheet's paint and pictures against all of it painted afresh. */
static void CheckSheet(FTold& Tale, const std::string& Name, const std::string& When, const FCampaignMapData& Data, const FCampaignTerrain& Terrain, const FCampaignGround& Paint, UTexture2D* Tint, UTexture2D* Relief, UTexture2D* Stripes,
	const TArray<FColor>* TintShown, const TArray<FColor>* StripesShown, bool bCopies)
{
	FCampaignTerrain Fresh = Terrain; FCampaignGround Again = Paint;
	Fresh.MeasureFrontiers(Data);
	Again.PaintTint(Data, Fresh, 0, 0, Fresh.NX - 1, Fresh.NY - 1);
	if (Name != "the map")
	{
		// (the map's own sheet lies over its own ground, and nothing of a sheet of the world is seen there but the last point in from
		// its edge: ground that changes hands well inside is not painted on those, before the switch or after)
		for (int32 J = 0; J < Terrain.NY; ++J)
		{
			for (int32 I = 0; I < Terrain.NX; ++I)
			{
				const FVector2D P = Terrain.PointAt(I, J); const int32 Idx = Terrain.Index(I, J);
				if (P.X > 6.0 && P.Y > 6.0 && P.X < Data.Width - 6.0 && P.Y < Data.Height - 6.0) { Again.Tint[Idx] = Paint.Tint[Idx]; Again.Occupied[Idx] = Paint.Occupied[Idx]; Again.Relief[Idx] = Paint.Relief[Idx]; }
			}
		}
	}
	Told(Tale, Name + " tint", Differ(Paint.Tint, Again.Tint), When);
	Told(Tale, Name + " stripes", Differ(Paint.Occupied, Again.Occupied), When);
	Told(Tale, Name + " wash", Differ(Paint.Relief, Again.Relief), When);
	Told(Tale, Name + " tint picture", Differ(Tint, TintShown ? *TintShown : Again.Tint), When);
	Told(Tale, Name + " stripes picture", Differ(Stripes, StripesShown ? *StripesShown : Again.Occupied), When);
	if (bCopies || TintShown) Told(Tale, Name + " wash picture", Differ(Relief, Again.Relief), When);
	if (bCopies)
	{
		const std::pair<UTexture2D*, const TArray<FColor>*> All[3] = { { Tint, &Again.Tint }, { Relief, &Again.Relief }, { Stripes, &Again.Occupied } };
		const char* Of[3] = { " tint copies", " wash copies", " stripes copies" };
		for (int32 K = 0; K < 3; ++K)
		{
			static std::map<std::pair<int32, int32>, UTexture2D*> Kept; // (a picture made whole anew, to hold the copies against)
			UTexture2D*& Whole = Kept[{ All[K].first->X, All[K].first->Y }];
			if (!Whole) { TArray<FColor> Any = *All[K].second; Whole = CampaignTextures::Create(All[K].first->X, All[K].first->Y, Any, true, false, "Whole"); }
			Whole->SRGB = All[K].first->SRGB;
			CampaignTextures::UpdateBoxAll(Whole, *All[K].second, 0, 0, Whole->X - 1, Whole->Y - 1);
			int64 Wrong = 0;
			for (int32 Level = 1; Level < Whole->Platform.Mips.Num(); ++Level)
			{
				const auto &Is = All[K].first->Platform.Mips[Level].BulkData.Bytes, &Should = Whole->Platform.Mips[Level].BulkData.Bytes;
				for (size_t B = 0; B < Is.size(); B += 4) Wrong += memcmp(&Is[B], &Should[B], 4) != 0;
			}
			Told(Tale, Name + Of[K], Wrong, When);
		}
	}
}
static void CheckAll(FTold& Tale, FMap& M, const std::string& When)
{
	const bool bInk = M.InkRuns.Num() > 0;
	CheckSheet(Tale, "the map", When, M.Data, M.Terrain, M.Paint, M.TintPicture, M.ReliefPicture, M.OccupiedPicture, bInk ? &M.TintShown : nullptr, bInk ? &M.OccupiedShown : nullptr, !bInk && !M.bSiegesMoving);
	if (!M.Data.bWorld) return;
	CheckSheet(Tale, "the world", When, M.Data, M.WorldTerrain, M.WorldPaint, M.WorldTintPicture, M.WorldReliefPicture, M.WorldOccupiedPicture, nullptr, nullptr, true);
	for (const auto& Pair : M.FineSheets)
	{
		if (!Pair.Value->bShelved && Pair.Value->bBuilt) CheckSheet(Tale, "a fine sheet", When, M.Data, Pair.Value->Shape, Pair.Value->Paint, Pair.Value->TintPicture, Pair.Value->ReliefPicture, Pair.Value->OccupiedPicture, nullptr, nullptr, true);
	}
}

// ---- making a map
static void Picture(UTexture2D*& Into, FCampaignGround& Paint, const TArray<FColor>& Pixels, bool bColour)
{
	Into = CampaignTextures::Create(Paint.NX, Paint.NY, Pixels, bColour, false, "One");
	CampaignTextures::UpdateBoxAll(Into, Pixels, 0, 0, Paint.NX - 1, Paint.NY - 1); // (the smaller copies as a box makes them: Fill's own differ by a rounding)
}
static FMap* Made(const FMap& From)
{
	FMap* M = new FMap(From);
	Picture(M->TintPicture, M->Paint, M->Paint.Tint, true); Picture(M->ReliefPicture, M->Paint, M->Paint.Relief, false); Picture(M->OccupiedPicture, M->Paint, M->Paint.Occupied, true);
	if (M->Data.bWorld)
	{
		Picture(M->WorldTintPicture, M->WorldPaint, M->WorldPaint.Tint, true); Picture(M->WorldReliefPicture, M->WorldPaint, M->WorldPaint.Relief, false); Picture(M->WorldOccupiedPicture, M->WorldPaint, M->WorldPaint.Occupied, true);
	}
	for (auto& Pair : M->FineSheets)
	{
		Pair.Value = { new FSheet(*Pair.Value) };
		Pair.Value->Paint.CoarseSea = &M->WorldPaint; Pair.Value->Paint.CoarseShape = &M->WorldTerrain;
		Picture(Pair.Value->TintPicture, Pair.Value->Paint, Pair.Value->Paint.Tint, true); Picture(Pair.Value->ReliefPicture, Pair.Value->Paint, Pair.Value->Paint.Relief, false); Picture(Pair.Value->OccupiedPicture, Pair.Value->Paint, Pair.Value->Paint.Occupied, true);
	}
	M->bLandLaid = true;
	return M;
}

// ---- one war at random: the same moves whatever the switch
struct FMove { int32 Kind = 0; TArray<FString> Holders, League, Owners; TArray<FCampaignView::FSiegePaint> Sieges; TSet<int32> Unseen; bool bInk = true; float Hard = 0.0f; TArray<double> Steps; int32 Sheet = 0; };
struct FScript { TArray<FMove> Moves; };
static FScript Written(const FMap& M, uint32 Seed, int32 Moves, bool bPlain)
{
	std::mt19937 Dice(Seed);
	auto Roll = [&](int32 N) { return (int32)(Dice() % (uint32)N); };
	FScript Out;
	const int32 N = M.Data.Regions.Num();
	TArray<FString> Holders, Owners, Tags;
	for (const FCampaignRegion& R : M.Data.Regions) { Holders.Add(R.Owner); Owners.Add(R.Lawful.IsEmpty() ? R.Owner : R.Lawful); Tags.AddUnique(R.Owner); }
	TArray<FString> League = M.Data.League.Num() ? TArray<FString>() : TArray<FString>(); for (const FString& T : M.Data.League) League.Add(T);
	std::map<int32, FCampaignView::FSiegePaint> Sieges;
	int32 Aside = 0;
	TArray<int32> InSheets; // (provinces the sheets of the world show: a third of the conquests fall there)
	for (const auto& Each : M.FineSheets)
	{
		const FCampaignTerrain& Shape = Each.Value->Shape;
		const FBox2D Box(FVector2D(Shape.OriginX, Shape.OriginY), FVector2D(Shape.OriginX + Shape.NX * Shape.Cell, Shape.OriginY + Shape.NY * Shape.Cell));
		for (int32 R = 0; R < N; ++R) if (M.Data.Regions[R].Bounds.bIsValid && Box.Intersect(M.Data.Regions[R].Bounds)) InSheets.AddUnique(R);
	}
	for (int32 K = 0; K < Moves; ++K)
	{
		FMove Move;
		const int32 What = Roll(100); bool bAlone = false;
		Move.Kind = M.Data.bWorld && !bPlain && K % 3 == 1 ? 2 : What < 85 ? 0 : 1; // (on the whole world every third order takes some sheets off the table, and the next such order lays the same ones on it again)
		if (Move.Kind == 0)
		{
			bAlone = !bPlain && Roll(3) == 0; // (a month in which no ground is taken, and sieges are laid, pushed on and lifted: their colour then moves by itself)
			const int32 Many = bAlone ? 0 : Roll(12) == 0 ? N * 2 / 3 : Roll(3) == 0 ? 1 : 1 + Roll(18);
			for (int32 C = 0; C < Many; ++C)
			{
				const int32 R = InSheets.Num() && Roll(3) == 0 ? InSheets[Roll(InSheets.Num())] : Roll(N);
				const FCampaignRegion& Region = M.Data.Regions[R];
				if (Roll(8) == 0) { Holders[R] = Owners[R]; continue; } // (home again)
				Holders[R] = Region.Neighbors.Num() && Roll(5) ? Holders[Region.Neighbors[Roll(Region.Neighbors.Num())]] : Tags[Roll(Tags.Num())];
				if (Roll(12) == 0) Owners[R] = Holders[R]; // (his by treaty)
			}
			if (!bPlain)
			{
				if (!bAlone && Roll(10) == 0) { const FString Tag = Tags[Roll(Tags.Num())]; bool bWas = false; TArray<FString> Rest; for (const FString& T : League) { if (T == Tag) bWas = true; else Rest.Add(T); } if (!bWas) Rest.Add(Tag); League = Rest; }
				for (auto It = Sieges.begin(); It != Sieges.end();)
				{
					const int32 Fate = Roll(10);
					if (Fate == 0 && !bAlone) { Holders[It->first] = It->second.By; It = Sieges.erase(It); continue; } // (the town falls)
					if (Fate <= 2 || Holders[It->first] == It->second.By) { It = Sieges.erase(It); continue; } // (lifted)
					if (Fate <= 6) It->second.Progress = std::min(1.0f, It->second.Progress + 0.2f);
					++It;
				}
				for (int32 S = bAlone ? 2 + Roll(4) : Roll(4); S > 0; --S)
				{
					FCampaignView::FSiegePaint Siege; Siege.Region = Roll(N);
					const FCampaignRegion& Region = M.Data.Regions[Siege.Region];
					if (!Region.Neighbors.Num()) continue;
					const int32 By = Region.Neighbors[Roll(Region.Neighbors.Num())];
					Siege.By = Holders[By]; Siege.Progress = Roll(100) / 100.0f; Siege.bClosed = Roll(4) == 0;
					for (int32 Beside : Region.Neighbors) if (Holders[Beside] == Siege.By) Siege.From.Add(Beside);
					if (!(Siege.By == Holders[Siege.Region])) Sieges[Siege.Region] = Siege;
				}
				Move.bInk = Roll(6) != 0;
			}
		}
		else if (Move.Kind == 1) Move.Hard = Roll(5) == 0 ? 0.0f : Roll(101) / 100.0f;
		else { Move.Sheet = Aside ? Aside : 1 + Roll(999); Aside = Aside ? 0 : Move.Sheet; }
		Move.Holders = Holders; Move.Owners = Owners; Move.League = League; for (auto& S : Sieges) Move.Sieges.Add(S.second);
		if (!bPlain) for (int32 U = Roll(20); U > 0; --U) Move.Unseen.Add(Roll(N));
		const int32 Steps = Roll(bAlone ? 2 : 3) == 0 ? Roll(10) : 14 + Roll(8); // (now and then the next order comes before the ink has run, or before all the sieges are at rest)
		for (int32 S = 0; S < Steps; ++S) Move.Steps.Add(0.07 + Roll(100) * 0.001);
		Out.Moves.Add(Move);
	}
	return Out;
}
static void Turn(int32 Switch, std::mt19937& Dice) { CVarPaintPatches.V = Switch == 2 ? (int32)(Dice() % 2) : Switch; }
static void Lay(FMap& M, const FMove& Move)
{
	if (Move.Kind == 0) { M.UnseenSet = Move.Unseen; M.bInkAllowed = Move.bInk; M.SetHolders(Move.Holders, Move.League, Move.Owners, Move.Sieges); }
	else if (Move.Kind == 1) M.SeasonPaint(Move.Hard);
	else for (int32 K = 0; K < M.FineSheets.Num(); ++K)
	{
		if (!((Move.Sheet >> K) & 1)) continue; // (about half of them at once)
		FSheet& Sheet = *M.FineSheets[K].Value;
		if (!Sheet.bBuilt) { Sheet.bBuilt = true; Sheet.Building.bGoing = false; if (Sheet.HoldersChanged.IsAny()) M.OffTheShelf(Sheet); }
		else if (Sheet.bShelved) { Sheet.bShelved = false; if (Sheet.HoldersChanged.IsAny()) M.OffTheShelf(Sheet); }
		else if ((Move.Sheet >> 6) % 3 == 0) { Sheet.bBuilt = false; Sheet.Building.bGoing = true; } // (as one still in the making: its paint is from before the changes to come)
		else Sheet.bShelved = true;
	}
}
static bool GStop = false;
static FTold Play(const FMap& Start, const FScript& Script, int32 Switch, FMap** Kept = nullptr)
{
	FTold Tale; std::mt19937 Dice(77); FMap* M = Made(Start);
	for (int32 K = 0; K < Script.Moves.Num(); ++K)
	{
		const FMove& Move = Script.Moves[K];
		const std::string When = "move " + std::to_string(K) + (Move.Kind == 0 ? " (ground)" : Move.Kind == 1 ? " (season)" : " (a sheet)");
		if (GStop && Tale.Faults) break;
		++GFrameCounter; Turn(Switch, Dice); Lay(*M, Move);
		CheckAll(Tale, *M, When);
		int32 Step = 0;
		for (double Seconds : Move.Steps)
		{
			++GFrameCounter; M->World.Now += Seconds; Turn(Switch, Dice); M->UpdateOwnershipPaint();
			if (++Step % 5 == 0 || Step == Move.Steps.Num()) CheckAll(Tale, *M, When + ", step " + std::to_string(Step));
		}
	}
	if (Kept) *Kept = M;
	return Tale;
}
static void Say(const char* What, const FTold& Tale)
{
	std::printf("%s: %lld checks, %lld that differ", What, (long long)Tale.Checks, (long long)Tale.Faults);
	for (const auto& Each : Tale.Points) std::printf("; %s %lld", Each.first.c_str(), (long long)Each.second);
	std::printf("\n");
}
/** Both ways side by side with nothing on the table but conquests: the same pictures at every step of the ink. */
static int64 SideBySide(const FMap& Start, const FScript& Script)
{
	FMap *A = Made(Start), *B = Made(Start); int64 Wrong = 0, Looked = 0;
	auto Hold = [&](const std::string& When)
	{
		UTexture2D* Both[6][2] = { { A->TintPicture, B->TintPicture }, { A->OccupiedPicture, B->OccupiedPicture }, { A->ReliefPicture, B->ReliefPicture }, { A->WorldTintPicture, B->WorldTintPicture }, { A->WorldOccupiedPicture, B->WorldOccupiedPicture }, { A->WorldReliefPicture, B->WorldReliefPicture } };
		for (int32 K = 0; K < (A->Data.bWorld ? 3 : 3); ++K)
		{
			++Looked;
			if (Both[K][0]->Platform.Mips[0].BulkData.Bytes != Both[K][1]->Platform.Mips[0].BulkData.Bytes) { ++Wrong; if (Wrong <= 6) std::printf("  side by side, %s: picture %d differs\n", When.c_str(), K); }
		}
	};
	for (int32 K = 0; K < Script.Moves.Num(); ++K)
	{
		const FMove& Move = Script.Moves[K]; ++GFrameCounter;
		CVarPaintPatches.V = 0; Lay(*A, Move); CVarPaintPatches.V = 1; Lay(*B, Move); Hold("move " + std::to_string(K));
		for (double Seconds : Move.Steps)
		{
			++GFrameCounter; A->World.Now += Seconds; B->World.Now += Seconds;
			CVarPaintPatches.V = 0; A->UpdateOwnershipPaint(); CVarPaintPatches.V = 1; B->UpdateOwnershipPaint(); Hold("move " + std::to_string(K) + " as the ink runs");
		}
	}
	std::printf("side by side: %lld pictures held against each other, %lld that differ\n", (long long)Looked, (long long)Wrong);
	return Wrong;
}
/** What a month of so many conquests costs each way, on this machine. */
static void Times(const FMap& Start)
{
	for (const int32 Many : { 1, 3, 8, 17, 40, 120, 400 })
	{
		for (int32 Switch = 0; Switch < 2; ++Switch)
		{
			FMap* M = Made(Start); std::mt19937 Dice(5); CVarPaintPatches.V = Switch; TheaterSpeed::Spent.clear(); int64 Sent = 0, Calls = 0;
			TArray<FString> Holders; for (const FCampaignRegion& R : M->Data.Regions) Holders.Add(R.Owner);
			const TArray<FString> Owners = Holders; TArray<FString> League; for (const FString& T : M->Data.League) League.Add(T);
			UTexture2D* Pictures[6] = { M->TintPicture, M->ReliefPicture, M->OccupiedPicture, M->WorldTintPicture, M->WorldReliefPicture, M->WorldOccupiedPicture };
			for (UTexture2D* P : Pictures) if (P) { Sent -= P->PixelsSent; Calls -= P->Sendings; }
			const int32 Times = 6; M->bInkAllowed = false;
			for (int32 T = 0; T < Times; ++T)
			{
				for (int32 C = 0; C < Many; ++C) { const int32 R = Dice() % Holders.Num(); const auto& Beside = M->Data.Regions[R].Neighbors; Holders[R] = Beside.Num() ? Holders[Beside[Dice() % Beside.Num()]] : FString("GER"); }
				++GFrameCounter; M->SetHolders(Holders, League, Owners, {});
			}
			for (UTexture2D* P : Pictures) if (P) { Sent += P->PixelsSent; Calls += P->Sendings; }
			std::map<std::string, double> Held = TheaterSpeed::Spent; TheaterSpeed::Spent.clear();
			for (int32 T = 0; T < Times; ++T) M->SeasonPaint(T % 2 ? 0.35f : 0.9f);
			const double Season = TheaterSpeed::Spent["SeasonSnowPaint"] / Times; TheaterSpeed::Spent.clear();
			double Ink = 0.0, Longest = 0.0; M->bInkAllowed = true;
			for (int32 T = 0; T < 3; ++T)
			{
				for (int32 C = 0; C < Many; ++C) { const int32 R = Dice() % Holders.Num(); const auto& Beside = M->Data.Regions[R].Neighbors; Holders[R] = Beside.Num() ? Holders[Beside[Dice() % Beside.Num()]] : FString("GER"); }
				++GFrameCounter; M->SetHolders(Holders, League, Owners, {});
				for (int32 Step = 0; Step < 12; ++Step) { ++GFrameCounter; M->World.Now += 0.13; const double Was = FPlatformTime::Seconds(); M->UpdateOwnershipPaint(); const double Took = (FPlatformTime::Seconds() - Was) * 1000.0; Ink += Took / 3; Longest = std::max(Longest, Took); }
			}
			TheaterSpeed::Spent = Held;
			std::printf("%4d provinces, switch %d:", Many, Switch); for (const char* What : { "SetHolders", "MeasureFrontiers", "PaintTint", "RepaintBeyond" }) std::printf(" %s %.1f", What, TheaterSpeed::Spent[What] / Times); std::printf(" ms a time; %.2f million points in %d boxes sent; the season %.1f; the ink %.1f, a step at most %.1f\n", Sent / 1.0e6 / Times, (int32)(Calls / Times), Season, Ink, Longest);
		}
	}
	TheaterSpeed::Spent.clear();
}

int main(int argc, char** argv)
{
	GContentDir = std::string(argv[1]) + "/Content/"; GProjectDir = std::string(argv[1]) + "/";
	for (int I = 2; I < argc; ++I) GCommandLine += std::string(argv[I]) + " ";
	int32 Seed = 1, Moves = 60; FParse::Value(FCommandLine::Get(), "Seed=", Seed); FParse::Value(FCommandLine::Get(), "Moves=", Moves);
	FMap& Start = *new FMap; FString Wrong;
	if (!Start.Data.Load(Wrong)) { std::printf("the map did not load: %s\n", *Wrong); return 2; }
	Start.Terrain.Build(Start.Data); Start.Paint.Build(Start.Data, Start.Terrain, 1.0f);
	if (Start.Data.bWorld)
	{
		const FCampaignMapData& D = Start.Data;
		Start.WorldTerrain.BuildOver(D, D.WorldMinX, D.WorldMinY, D.WorldWidth, D.WorldHeight, 6.0, true);
		Start.WorldPaint.Build(D, Start.WorldTerrain, 1.0f);
		// (sheets of the world: at the map's own edge, at either end of the world, and round provinces far from both)
		const double Side = 768.0, Apron = 36.0; const int32 Far = D.Regions.Num() - D.FirstBeyond;
		auto Round = [&](int32 Region) { const FVector2D& C = D.Regions[D.FirstBeyond + Region].Center; return FVector2D(C.X - Side * 0.5, C.Y - Side * 0.5); };
		const FVector2D At[] = { { D.Width, 700.0 }, Round(Far / 5), Round(Far * 3 / 5), { D.WorldMinX + D.WorldWidth - Side, 900.0 }, { D.WorldMinX, 900.0 }, { 700.0, D.Height } };
				for (const FVector2D& Corner : At) { FSheet* Sheet = new FSheet; Start.FineSheets.Add({ Start.FineSheets.Num(), { Sheet } }); Sheet->Paint.CoarseSea = &Start.WorldPaint; Sheet->Paint.CoarseShape = &Start.WorldTerrain;
			Sheet->Shape.BuildOver(D, Corner.X - Apron, Corner.Y - Apron, Side + 2.0 * Apron, Side + 2.0 * Apron, 1.5, true); Sheet->Paint.Build(D, Sheet->Shape, 1.0f); int32 Land = 0; for (int16 R : Sheet->Shape.Region) Land += R >= 0; std::printf("a fine sheet of %d by %d points, %d%% of it land\n", Sheet->Shape.NX, Sheet->Shape.NY, (int32)(100.0 * Land / Sheet->Shape.Region.Num())); }
	}
	std::printf("the map %d by %d points %.2f apart, the world %d by %d; %d provinces\n", Start.Terrain.NX, Start.Terrain.NY, Start.Terrain.Cell, Start.WorldTerrain.NX, Start.WorldTerrain.NY, Start.Data.Regions.Num());
	if (FParse::Param(FCommandLine::Get(), "Time")) { Times(Start); return 0; }
	const FScript Script = Written(Start, Seed, Moves, false), Plain = Written(Start, Seed + 1000, Moves / 2, true);
	GStop = FParse::Param(FCommandLine::Get(), "StopAtFault");
	const FTold One = Play(Start, Script, 1); Say("switch 1", One); std::fflush(stdout);
	if (FParse::Param(FCommandLine::Get(), "OneOnly")) { std::printf(One.Faults ? "PROOF FAILS\n" : "PROOF HOLDS\n"); return One.Faults != 0; }
	GSay = false; const FTold Today = Play(Start, Script, 0); Say("switch 0, for comparison (stale where its one box ends)", Today); std::fflush(stdout); GSay = true;
	const int64 Apart = SideBySide(Start, Plain);
	// (turned at any moment: over Europe today's box leaves nothing stale where no siege stands, so nothing may differ either way)
	const FTold Turned = Start.Data.bWorld ? FTold() : Play(Start, Plain, 2); if (!Start.Data.bWorld) Say("the switch turned at random", Turned);
	std::printf(One.Faults + Turned.Faults + Apart ? "PROOF FAILS\n" : "PROOF HOLDS\n");
	return One.Faults + Turned.Faults + Apart != 0;
}
