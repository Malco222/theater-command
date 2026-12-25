// The campaign map's fourth look (release 2: tc.Map.TrueWoods, TrueFields, TrueRivers, TrueSmoke; and the ground, the trees and the sheet of TrueTowns) without the engine.
// Builds Campaign/CampaignTrueLand.cpp and CampaignTrueWoods.cpp as they are, and the rivers' and the smoke's lines cut
// out of CampaignMapActor.cpp (cut.py), on the engine's stand-ins of shim/, runs them and counts faults.
//   land_test [rivers.txt net.txt]   the checks, and over Europe's own rivers, tracks and crossings where they are given (run.sh writes them)
//   land_test bridges <rivers.txt> <net.txt> <x> <y> <out.txt>   the rivers, tracks and bridges round a place of Europe, for a picture (draw_land.py)
//   land_test land <out.txt>     the test's own country, its trees, their shade and its rivers, for a picture (draw_land.py)
//   land_test smoke <out.txt> <seconds>   the billows of a small scene at that moment, for a picture (draw_smoke.py)

#include <chrono>
#include <vector>

#include "Campaign/CampaignMapActor.h"
#include "Campaign/BigWorks.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignTextures.h"
#include "Campaign/CampaignTrueLand.h"
#include "Campaign/CampaignTrueWoods.h"
#include "Campaign/MapBridges.h"
#include "Campaign/MapCrowns.h"
#include "Campaign/MapFields.h"
#include "Campaign/MapRivers.h"
#include "Campaign/MapSeats.h"
#include "Campaign/MapSmoke.h"
#include "Campaign/MapTowns.h"
#include "Campaign/MapWoods.h"
#include "ProceduralMeshComponent.h"

int32 Warned = 0;
std::string Words = "-TheaterTrueWoods -TheaterTrueFields=1 -TheaterTrueRivers -TheaterTrueSmoke -TheaterTrueTowns -TheaterTrueLandLook=Sand:1,Smoke:1.0 ";
bool bMaterialsMade = true;
double FPlatformTime::Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

namespace
{
	int32 Faults = 0;
	void Wants(bool bIs, const char* What, double Was = 0.0)
	{
		if (!bIs)
		{
			++Faults;
			std::printf("  FAULT: %s (%.4f)\n", What, Was);
		}
	}
	CampaignTextures::FLevels Kept;
	int32 Textures = 0;
	FLinearColor RiverDayTint() { return FLinearColor(0.42f, 0.62f, 0.78f); }
	struct FTint { double X = 0.5, Y = 0.5, Z = 0.5; } RiverHaze;
	struct FSwitchedOn { int32 GetValueOnGameThread() const { return 1; } } CVarFireGlow;
}

void CampaignTextures::MakeLevels(int32 Width, int32 Height, const TArray<FColor>& Pixels, bool bColour, FLevels& Out, bool)
{
	Out.Width = Width;
	Out.Height = Height;
	Out.bColour = bColour;
	Out.Each.Add(Pixels);
	Out.Sizes.Add(FIntPoint(Width, Height));
	double Sum[3] = {};
	for (const FColor& Dot : Pixels) { Sum[0] += Dot.R; Sum[1] += Dot.G; Sum[2] += Dot.B; }
	TArray<FColor> Mean;
	Mean.Add(FColor(static_cast<uint8>(Sum[0] / Pixels.Num() + 0.5), static_cast<uint8>(Sum[1] / Pixels.Num() + 0.5), static_cast<uint8>(Sum[2] / Pixels.Num() + 0.5)));
	Out.Each.Add(Mean);
	Out.Sizes.Add(FIntPoint(1, 1));
}
UTexture2D* CampaignTextures::CreateFromLevels(const FLevels& Levels, bool, const FName&, bool, bool)
{
	Kept = Levels;
	++Textures;
	return new UTexture2D;
}

double ACampaignMapActor::HeightAt(double X, double Y) const
{
	const double GX = FMath::Clamp(X / Terrain.Cell, 0.0, Terrain.NX - 1.001), GY = FMath::Clamp(Y / Terrain.Cell, 0.0, Terrain.NY - 1.001);
	const int32 I = FMath::FloorToInt32(GX), J = FMath::FloorToInt32(GY);
	const double FX = GX - I, FY = GY - J;
	return FMath::Lerp(FMath::Lerp(static_cast<double>(Terrain.Height[Terrain.Index(I, J)]), static_cast<double>(Terrain.Height[Terrain.Index(I + 1, J)]), FX), FMath::Lerp(static_cast<double>(Terrain.Height[Terrain.Index(I, J + 1)]), static_cast<double>(Terrain.Height[Terrain.Index(I + 1, J + 1)]), FX), FY);
}
float ACampaignMapActor::SnowLying(const FVector2D&, float Hard, float) { return Hard; }

#define LogTheater LogTheater
#include "true_land_functions.inc"
#include "true_seat_functions.inc"

void ACampaignMapActor::TestLayRivers()
{
	FCampaignMeshBuffers& Into = TestRivers;
	FCampaignMeshBuffers& Damps = TestDamps;
	const bool bKeepInks = true, bRiverBeyond = false, bRises = true;
	TArray<FColor> PlainInks[2];
	TArray<int32> InkRegions[2], HazeSet;
	HazeSet.Add(7);
	const int32 Kind = 0;
	const double Lift = 0.12;
	auto GroundAt = [this](double X, double Y) { return static_cast<float>(HeightAt(X, Y)); };
	TArray<FRiverCut>& Cuts = RiverCuts;
	Cuts.Reset();
	auto LayRiver = [&](int32 RiverIndex)
	{
		const TArray<FVector2D> Path = Land.Rivers[RiverIndex].Course;
		const double Broad = TestBroads.IsValidIndex(RiverIndex) ? TestBroads[RiverIndex] : 0.9;
		RiverPaths.Add(Path);
		TArray<double>& Halves = RiverHalf.AddDefaulted_GetRef();
		auto Sinks = [](double) { return 1.0; }; // (tc.Map.RiverMouths: none of these rivers ends in a swamp)
#include "true_rivers.inc"
	};
	for (int32 RiverIndex = 0; RiverIndex < Land.Rivers.Num(); ++RiverIndex) { LayRiver(RiverIndex); }
	Wants(PlainInks[0].Num() == Into.Vertices.Num() && InkRegions[0].Num() == Into.Vertices.Num(), "a river's point has no ink kept");
}

void ACampaignMapActor::TestSmoke(float CameraDistance, const FVector& CameraFocus)
{
	const double Now = TestNow, Unit = UnitScale * 2.1, PixelsAtOne = 1500.0;
	const FVector EyeAt = TestEye, Right = TestRight, Up = TestUp, Wind(0.25, 0.9, 0.0);
	const FLinearColor SmokeHour = FMath::Lerp(FLinearColor(1.0f, 1.0f, 1.0f), FLinearColor(0.30f, 0.38f, 0.58f), GetMoonlight());
	bool bDrawingLight = false;
#include "true_smoke_tint.inc"
	Discs.Reset();
	auto Draw = [&](const FVector& Where, double Radius, const FLinearColor& Colour, float Alpha)
	{
		if (Alpha > 0.004f)
		{
			FLinearColor Ink = AtThisHour(Colour);
			Ink.A = Alpha;
			Discs.Add(FDisc{ Where, Radius, Ink });
		}
	};
#include "true_smoke.inc"
#include "true_smoke_laid.inc"
}

namespace
{
	double Hills(double X, double Y) { return 1.6 + 1.4 * std::sin(X * 0.07) * std::cos(Y * 0.05) + 0.5 * std::sin(X * 0.31 + Y * 0.23); }

	/** A country of 240 by 240 units: hills, a wood in the west and patches east of it, a town, a railway, a sea in the north-east corner. */
	void Country(ACampaignMapActor& Map)
	{
		Map.Data.Width = Map.Data.Height = 240.0;
		Map.Terrain.NX = Map.Terrain.NY = 161;
		const int32 Points = 161 * 161;
		Map.Terrain.Height.SetNum(Points);
		Map.Terrain.Region.SetNum(Points);
		Map.Paint.Ground.SetNum(Points);
		Map.Paint.Cover.SetNum(Points);
		Map.Paint.Masks.SetNum(Points);
		for (int32 J = 0; J < 161; ++J)
		{
			for (int32 I = 0; I < 161; ++I)
			{
				const double X = I * 1.5, Y = J * 1.5;
				const int32 At = J * 161 + I;
				const bool bSea = X + (240.0 - Y) * 0.2 > 225.0;
				Map.Terrain.Height[At] = static_cast<float>(bSea ? -1.0 : FMath::Max(Hills(X, Y), 0.05));
				Map.Terrain.Region[At] = static_cast<std::int16_t>(X < 120.0 ? 0 : 1);
				const double Wooded = X < 80.0 ? 0.85 : 0.45 + 0.45 * std::sin(X * 0.11) * std::sin(Y * 0.09);
				Map.Paint.Ground[At] = FColor(90, 100, 60, static_cast<uint8>(bSea ? 0 : 255.0 * Wooded));
				Map.Paint.Cover[At] = FColor(static_cast<uint8>(255.0 * (1.0 - Wooded)), 0, 0, 0);
				Map.Paint.Masks[At] = FColor(0, 0, 0, 0);
			}
		}
		FCampaignRegion West, East;
		West.Center = FVector2D(40.0, 120.0);
		East.Id = 1;
		East.Center = FVector2D(170.0, 100.0);
		Map.Data.Regions.Add(West);
		Map.Data.Regions.Add(East);
		Map.RoofsOf = { { 0, 5.0 }, { 1, 6.0 } };
		FLandRail Rail;
		Rail.A = 0;
		Rail.B = 1;
		Rail.At = FVector2D(110.0, 90.0);
		Map.Land.Rails.Add(Rail);
		Map.GunClearings.Add(FVector2D(60.0, 60.0));
		Map.TreeClearingsKept.SetNum(2);
		Map.TreeClearingsKept[0].Add(FVector2D(30.0, 200.0));
		// (an airfield in the wood, askew)
		ACampaignMapActor::FSeatGround Field;
		Field.Middle = FVector2D(112.0, 68.0);
		Field.Turn = 24.0;
		Field.HalfLong = 4.8;
		Field.HalfWide = 2.6;
		Field.Region = 0;
		Map.SeatGrounds.Add(Field);
		// (the next coarser sheet of the ground)
		Map.HomeLand.Heights.SetNum(2);
		Map.HomeLand.Sizes.Add(FIntPoint(161, 161));
		Map.HomeLand.Sizes.Add(FIntPoint(81, 81));
		for (int32 J = 0; J < 81; ++J) { for (int32 I = 0; I < 81; ++I) { Map.HomeLand.Heights[1].Add(Map.Terrain.Height[J * 2 * 161 + I * 2]); } }
		// three rivers: a winding one, a straight one, a short one with a hairpin
		FLandRiver Winding, Straight, Hairpin;
		for (int32 K = 0; K <= 120; ++K) { Winding.Course.Add(FVector2D(20.0 + K * 1.5, 150.0 + 9.0 * std::sin(K * 0.21) + 3.0 * std::sin(K * 0.7))); }
		for (int32 K = 0; K <= 30; ++K) { Straight.Course.Add(FVector2D(100.0, 230.0 - K * 5.0)); }
		for (int32 K = 0; K <= 24; ++K) { Hairpin.Course.Add(FVector2D(150.0 + 5.0 * std::cos(K * 0.17), 200.0 + 14.0 * std::sin(K * 0.17))); }
		Map.Land.Rivers.Append({ Winding, Straight, Hairpin });
	}

	void Finite(const TArray<FVector>& Points, const char* What)
	{
		for (const FVector& P : Points) { if (!(std::isfinite(P.X) && std::isfinite(P.Y) && std::isfinite(P.Z))) { Wants(false, What); return; } }
	}

	void Sheets()
	{
		std::printf("the sheets\n");
		TrueLand::Begin();
		// the trees
		Wants(TrueLand::LeafSheet() != nullptr, "no sheet of trees");
		{
			using namespace TheaterMapCrowns;
			Wants(Kept.Width == SheetSide && Kept.Each.Last().Num() == 1 && !Kept.bColour, "the trees' sheet is not whole");
			const int32 CellWide = SheetSide / Across, CellHigh = SheetSide / Down;
			for (int32 Level = 0; Level < 5; ++Level) // (as far down as a tree is seen: its share of leaf stays)
			{
				const int32 Side = SheetSide >> Level, W = CellWide >> Level, H = CellHigh >> Level;
				double Least = 1.0, Most = 0.0;
				for (int32 Cell = 0; Cell < Across * Down; ++Cell)
				{
					int32 Leaf = 0, Rim = 0;
					for (int32 J = 0; J < H; ++J)
					{
						for (int32 I = 0; I < W; ++I)
						{
							const FColor& Dot = Kept.Each[Level][((Cell / Across) * H + J) * Side + (Cell % Across) * W + I];
							Leaf += Dot.A >= 85 ? 1 : 0;
							Rim += Dot.A >= 85 && (I == 0 || I == W - 1 || J == 0) ? 1 : 0;
						}
					}
					const double Share = static_cast<double>(Leaf) / (W * H);
					Least = FMath::Min(Least, Share);
					Most = FMath::Max(Most, Share);
					Wants(Level > 1 || Rim == 0, "a tree runs over its picture's edge", Cell);
				}
				std::printf("  trees, level %d: %.0f%% to %.0f%% of a picture is leaf\n", Level, 100.0 * Least, 100.0 * Most);
				Wants(Least > 0.05 && Most < 0.85, "a tree is lost or a block", Least);
			}
		}
		// the smoke
		Wants(TrueLand::SmokeSheet() != nullptr, "no sheet of smoke");
		{
			using namespace TheaterMapSmoke;
			const int32 Side = Across * CellSide;
			Wants(Kept.Width == Side && Kept.bColour, "the smoke's sheet is not whole");
			for (int32 Cell = 0; Cell < Across * Down; ++Cell)
			{
				int32 Rim = 0;
				double Sum = 0.0;
				for (int32 J = 0; J < CellSide; ++J)
				{
					for (int32 I = 0; I < CellSide; ++I)
					{
						const FColor& Dot = Kept.Each[0][((Cell / Across) * CellSide + J) * Side + (Cell % Across) * CellSide + I];
						Sum += Dot.A / 255.0;
						if (I == 0 || J == 0 || I == CellSide - 1 || (J == CellSide - 1 && Cell / Across != Flame)) { Rim = FMath::Max(Rim, static_cast<int32>(Dot.A)); }
					}
				}
				Wants(Rim <= 6, "smoke is cut off at its picture's edge", Cell * 1000 + Rim);
				Wants(Sum / (CellSide * CellSide) > (Cell / Across == Torn ? 0.015 : 0.08), "a picture of smoke is empty", Sum / (CellSide * CellSide)); // (torn smoke is wisps)
			}
		}
		// the towns
		Wants(TrueLand::TownSheet() != nullptr, "no sheet of the towns");
		{
			using namespace TheaterMapTowns;
			Wants(Kept.Width == Wide && Kept.Height == High && !Kept.bColour, "the towns' sheet is not whole");
			Wants(Kept.Each.Num() == Levels, "the towns' sheet has not its own levels", Kept.Each.Num());
			for (int32 Level = 0; Level < Kept.Each.Num(); ++Level) { Wants(Kept.Each[Level].Num() == Kept.Sizes[Level].X * Kept.Sizes[Level].Y && Kept.Sizes[Level].X == Wide >> Level, "a level of the towns' sheet is not whole", Level); }
			for (int32 Strip = 0; Strip < Strips; ++Strip)
			{
				// (near one in the mean, so that a house keeps its country's own colour; and with something on it)
				double Sum = 0.0, Square = 0.0;
				const FStrip Of = StripOf(static_cast<EStrip>(Strip));
				int32 Dots = 0;
				for (int32 J = Of.Top + 2; J < Of.Top + Of.Deep - 2; J += 3)
				{
					for (int32 I = 0; I < Wide; I += 3)
					{
						const FColor& Dot = Kept.Each[0][J * Wide + I];
						const double Light = (Dot.R + Dot.G + Dot.B) / 765.0;
						Sum += Light;
						Square += Light * Light;
						++Dots;
					}
				}
				const double Mid = Sum / Dots, Rough = std::sqrt(FMath::Max(Square / Dots - Mid * Mid, 0.0));
				std::printf("  the towns' strip %d: %.2f bright, %.2f rough\n", Strip, Mid, Rough);
				Wants(Mid > 0.1 && Mid < 0.95 && Rough > 0.01, "a strip of the towns' sheet is empty", Mid);
			}
		}
		// the fields
		FLinearColor Mean(1.0f, 1.0f, 1.0f);
		Wants(TrueLand::FieldsSheet(Mean) != nullptr, "no sheet of fields");
		std::printf("  the fields' mean is %.3f %.3f %.3f of the ground's own colour\n", Mean.R, Mean.G, Mean.B);
		Wants(FMath::Min(Mean.R, FMath::Min(Mean.G, Mean.B)) > 0.75f && FMath::Max3(Mean.R, Mean.G, Mean.B) < 1.25f, "the fields change the land's colour as a whole", Mean.G);
		{
			double Seam = 0.0, Inside = 0.0;
			for (int32 K = 0; K < 2000; ++K)
			{
				const double Along = K * TheaterMapFields::Span / 2000.0;
				auto Apart = [](const TheaterMapFields::FShare& A, const TheaterMapFields::FShare& B) { return static_cast<double>(FMath::Abs(A.R - B.R) + FMath::Abs(A.G - B.G) + FMath::Abs(A.B - B.B)); };
				Seam += Apart(TheaterMapFields::At(0.004, Along), TheaterMapFields::At(TheaterMapFields::Span - 0.004, Along)) + Apart(TheaterMapFields::At(Along, 0.004), TheaterMapFields::At(Along, TheaterMapFields::Span - 0.004));
				Inside += Apart(TheaterMapFields::At(20.004, Along), TheaterMapFields::At(19.996, Along)) + Apart(TheaterMapFields::At(Along, 20.004), TheaterMapFields::At(Along, 19.996));
			}
			std::printf("  across the fields' seam %.4f, across any other line %.4f\n", Seam / 4000.0, Inside / 4000.0);
			Wants(Seam < 2.0 * Inside + 40.0, "the fields' sheet does not run on over its edge", Seam);
		}
	}

	void Planted(ACampaignMapActor& Map, bool bBanks)
	{
		const double Side = 40.0;
		TArray<FIntPoint> Squares;
		for (int32 J = 0; J < 6; ++J) { for (int32 I = 0; I < 6; ++I) { Squares.Add(FIntPoint(I, J)); } }
		TArray<FTrueSquare> Out;
		const double Began = FPlatformTime::Seconds();
		Map.LayTrueSquares(Squares, Side, Out);
		const double Took = FPlatformTime::Seconds() - Began;
		int32 Trees = 0, Dark = 0, Faces = 0, DarkFaces = 0;
		int32 Bare = 0, BareWhite = 0, Leafed = 0, Onward = 0, Steps = 0, RoundField = 0;
		double Carried = 0.0, White = 0.0;
		for (int32 K = 0; K < Out.Num(); ++K)
		{
			const FTrueSquare& One = Out[K];
			Trees += One.Trees;
			Faces += One.Faces.Num() / 3;
			Dark += One.Dark.Num();
			DarkFaces += One.DarkFaces.Num() / 3;
			Finite(One.Points, "a tree stands nowhere");
			Finite(One.Dark, "a shade lies nowhere");
			Wants(One.Points.Num() == (One.Trees > 0 ? One.Trees * 4 + 2 : 0) && One.Sheet.Num() == One.Points.Num() && One.Corner.Num() == One.Points.Num() && One.Lying.Num() == One.Points.Num() && One.Paint.Num() == One.Points.Num(), "a square's cards are not whole", K);
			for (int32 Face : One.Faces) { Wants(Face >= 0 && Face < One.Trees * 4, "a card's corner is not one of its own", Face); }
			for (int32 Tree = 0; Tree < One.Trees; ++Tree)
			{
				const FVector2D At = Map.WorldToMap(One.Points[Tree * 4]);
				const FIntPoint Of = Squares[K];
				Wants(At.X >= Of.X * Side - 1.0e-6 && At.X < (Of.X + 1) * Side + 1.0e-6 && At.Y >= Of.Y * Side - 1.0e-6 && At.Y < (Of.Y + 1) * Side + 1.0e-6, "a tree stands in its neighbour's square", K);
				Wants(FVector2D::Distance(At, Map.Data.Regions[0].Center) > 5.0 && FVector2D::Distance(At, Map.Data.Regions[1].Center) > 6.0, "a tree stands in a town");
				Wants(FVector2D::Distance(At, Map.GunClearings[0]) >= 4.6 - 1.0e-6 && FVector2D::Distance(At, Map.TreeClearingsKept[0][0]) >= 7.8 - 1.0e-6, "a tree stands where guns or a piece do");
				Wants(Map.SeatGrounds[0].Off(At) >= 0.9 - 1.0e-6, "a tree stands on an airfield");
				RoundField += Map.SeatGrounds[0].Off(At) < 6.0 ? 1 : 0;
				Wants(Map.HeightAt(At.X, At.Y) > -0.7, "a tree stands in the sea", Map.HeightAt(At.X, At.Y));
				for (int32 River = 0; River < Map.RiverPaths.Num(); ++River)
				{
					for (int32 P = 0; P < Map.RiverPaths[River].Num(); ++P)
					{
						Wants(FVector2D::Distance(At, Map.RiverPaths[River][P]) > Map.RiverHalf[River][P] + 0.2, "a tree stands in a river", River);
					}
				}
				const FColor& Ink = One.Paint[Tree * 4];
				Wants(Ink.R + Ink.G + Ink.B > 24, "a tree is black", Ink.G);
				// (snow: none where none lies; a leafless tree carries a little of it, a fir some, each its own share)
				const FVector2D& Sheet = One.Sheet[Tree * 4];
				const bool bBare = static_cast<int32>(Sheet.Y * TheaterMapCrowns::Down - 0.01) == 3;
				const double On = One.Lying[Tree * 4].X, Fallen = Map.WinterHard > 0.0f ? ACampaignMapActor::SnowLying(At, Map.WinterHard) : 0.0;
				Wants(On >= 0.0 && On <= (bBare ? 0.25 : 0.70) * Fallen + 1.0e-6, bBare ? "a leafless tree is white" : "a tree is white over", On);
				bBare ? ++Bare : ++Leafed;
				BareWhite += bBare && On > 0.2 ? 1 : 0;
				Carried += On;
				White += Fallen;
				if (Tree > 0)
				{
					++Steps;
					Onward += At.Y <= Map.WorldToMap(One.Points[Tree * 4 - 4]).Y + 1.5 * TheaterMapWoods::Spacing ? 1 : 0;
				}
			}
			for (int32 F = 0; F + 2 < One.DarkFaces.Num(); F += 3)
			{
				const FVector &A = One.Dark[One.DarkFaces[F]], &B = One.Dark[One.DarkFaces[F + 1]], &C = One.Dark[One.DarkFaces[F + 2]];
				const FVector Facing = (B - C) ^ (A - C);
				Wants(Facing.Z >= 0.0, "a shade looks down", Facing.Z);
			}
			for (int32 P = 0; P < One.Dark.Num(); ++P)
			{
				const FVector2D At = Map.WorldToMap(One.Dark[P]);
				const double Over = One.Dark[P].Z / 10.0 - FMath::Max(Map.HeightAt(At.X, At.Y), 0.0);
				Wants(Over > 0.02 && Over < 1.0, "a shade is under the ground or over it", Over); // (most where a cliff stands in the sea)
			}
			UProceduralMeshComponent* Mesh = Map.StandTrueSquare(One);
			Wants((Mesh != nullptr) == (One.Trees > 0 || One.DarkFaces.Num() > 0), "a square has no mesh");
			delete Mesh;
		}
		Wants(Onward > 0.95 * Steps, "a wood is not drawn from the eye's side", static_cast<double>(Onward) / FMath::Max(Steps, 1));
		if (White > 0.0)
		{
			Wants(Carried > 0.05 * White, "no tree carries snow in deep winter", Carried / White);
			std::printf("  in the snow: %d leafless trees and %d others, which carry %.2f of what lies on the ground\n", Bare, Leafed, Carried / White);
		}
		std::printf("  %s: %d trees on %.0f square units (%.2f a unit), %d faces, %d points and %d faces of shade, %.0f ms on one thread\n", bBanks ? "with the banks" : "the woods", Trees, 240.0 * 240.0, Trees / (240.0 * 240.0), Faces, Dark, DarkFaces, 1000.0 * Took);
		Wants(RoundField > 20, "the airfield does not stand in the wood", RoundField);
	}

	/** The towns' trodden ground and their trees (tc.Map.TrueTowns), laid with the woods; and which squares are planted again when a town is built again. */
	void Towns(ACampaignMapActor& Map)
	{
		std::printf("the towns' ground\n");
		using FTown = ACampaignMapActor::FTownGround;
		const double Side = 40.0;
		TArray<FIntPoint> Squares;
		for (int32 J = 0; J < 6; ++J) { for (int32 I = 0; I < 6; ++I) { Squares.Add(FIntPoint(I, J)); } }
		TArray<FTrueSquare> Before, After;
		Map.LayTrueSquares(Squares, Side, Before);
		// two towns, one across the line of four squares and one by the river
		auto Built = [&Map](int32 Region, double Wide)
		{
			FTown Town;
			Town.Region = Region;
			const FVector2D Middle = Map.Data.Regions[Region].Center;
			for (int32 K = 0; K < 60; ++K)
			{
				const double Out = Wide * std::sqrt((K + 0.5) / 60.0), Turn = K * 2.4;
				Town.Plots.Add(FVector(Middle.X + Out * std::cos(Turn), Middle.Y + Out * std::sin(Turn), 0.3 + 0.1 * (K % 4)));
			}
			for (int32 K = 0; K < 25; ++K) { Town.Trees.Add(FVector(Middle.X + 0.18 * K - 2.0, Middle.Y + 1.7 * std::sin(K * 1.3), 9.0 + K % 5)); }
			return Town;
		};
		auto Both = [&Built](double Wide) { TArray<FTown> All; All.Add(Built(0, Wide)); All.Add(Built(1, 4.2)); return All; };
		Map.KeepTownGrounds(Both(3.6));
		Wants(Map.TreesDue.Num() == 0, "a town asks for woods before any are planted", Map.TreesDue.Num());
		Map.TreeSquare = Side * Map.UnitScale;
		Map.TreeSquareOf = Squares;
		Map.LayTrueSquares(Squares, Side, After);
		int32 Asked = 0, Stand = 0, More = 0, Lit = 0;
		for (const FTown& Town : Map.TownGrounds) { Asked += Town.Trees.Num(); }
		for (int32 K = 0; K < Squares.Num(); ++K)
		{
			More += After[K].Trees - Before[K].Trees;
			Finite(After[K].Points, "a town's tree stands nowhere");
			Finite(After[K].Dark, "a town's ground lies nowhere");
			for (int32 Tree = Before[K].Trees; Tree < After[K].Trees; ++Tree)
			{
				const FVector2D At = Map.WorldToMap(After[K].Points[Tree * 4]);
				Stand += Map.TownGrounds.ContainsByPredicate([&At](const FTown& Town) { return Town.Trees.ContainsByPredicate([&At](const FVector& T) { return FVector2D::Distance(FVector2D(T.X, T.Y), At) < 0.02; }); }) ? 1 : 0;
			}
		}
		std::printf("  %d trees asked for, %d planted, %d of them where the town has them\n", Asked, More, Stand);
		Wants(More == Stand && More == Asked, "a town's trees are lost or stand elsewhere", More);
		// under every house the ground is dark, it lies just over the land, and it runs out to nothing (on the net's own knots: a tree's shade lies between them)
		auto Knot = [](const FVector2D& At) { return std::abs(At.X / 1.5 - std::round(At.X / 1.5)) < 1.0e-6 && std::abs(At.Y / 1.5 - std::round(At.Y / 1.5)) < 1.0e-6; };
		for (const FTown& Town : Map.TownGrounds)
		{
			for (const FVector& Plot : Town.Plots)
			{
				double Near = 1.0e9, Ink = 0.0, Over = 0.0;
				for (const FTrueSquare& One : After)
				{
					for (int32 P = 0; P < One.Dark.Num(); ++P)
					{
						const FVector2D At = Map.WorldToMap(One.Dark[P]);
						const double Off = FVector2D::Distance(At, FVector2D(Plot.X, Plot.Y));
						if (Off < Near && Knot(At)) { Near = Off; Ink = One.DarkPaint[P].A / 255.0; Over = One.Dark[P].Z / 10.0 - Map.HeightAt(At.X, At.Y); }
					}
				}
				Wants(Near < 1.1 && Ink > 0.45, "a house stands on clean grass", Ink);
				Wants(Over > 0.012 && Over < 0.03, "a town's ground covers its streets, or the land covers it", Over);
				Lit += Ink < 0.6 ? 1 : 0;
			}
		}
		std::printf("  %d of 120 houses stand on ground that is not quite dark\n", Lit);
		int32 Far = 0;
		for (const FTrueSquare& One : After)
		{
			for (int32 F = 0; F + 2 < One.DarkFaces.Num(); F += 3)
			{
				const FVector &A = One.Dark[One.DarkFaces[F]], &B = One.Dark[One.DarkFaces[F + 1]], &C = One.Dark[One.DarkFaces[F + 2]];
				Wants(((B - C) ^ (A - C)).Z >= 0.0, "a town's ground looks down");
			}
			for (int32 P = 0; P < One.Dark.Num(); ++P)
			{
				const FVector2D At = Map.WorldToMap(One.Dark[P]);
				if (!Knot(At)) { continue; }
				const double Off = FMath::Min(FVector2D::Distance(At, Map.Data.Regions[0].Center) - 3.6, FVector2D::Distance(At, Map.Data.Regions[1].Center) - 4.2);
				Far += Off > 5.0 && std::abs(One.Dark[P].Z / 10.0 - Map.HeightAt(At.X, At.Y) - 0.02) < 1.0e-6 && One.DarkPaint[P].A > 0 ? 1 : 0;
			}
		}
		Wants(Far == 0, "a town's dark ground runs out into the country", Far);
		// built again as they were: nothing is owed; one of them wider: its squares, and no others
		Map.KeepTownGrounds(Both(3.6));
		Wants(Map.TreesDue.Num() == 0, "towns that came out the same ask for new woods", Map.TreesDue.Num());
		Map.KeepTownGrounds(Both(4.4));
		std::printf("  a town built wider: %d of 36 squares are planted again\n", Map.TreesDue.Num());
		Wants(Map.TreesDue.Num() > 0 && Map.TreesDue.Num() <= 6, "a wider town asks for none or for all", Map.TreesDue.Num());
		for (int32 Due : Map.TreesDue) { Wants(FMath::Abs(Map.TreeSquareOf[Due].X * Side + 0.5 * Side - 40.0) < 40.0 + 1.0e-6 && FMath::Abs(Map.TreeSquareOf[Due].Y * Side + 0.5 * Side - 120.0) < 40.0 + 1.0e-6, "a square far from the town is planted again", Due); }
		Map.TreesDue.Reset();
		Map.KeepTownGrounds(TArray<FTown>());
		Wants(Map.TreesDue.Num() > 0, "a town that is gone leaves its trees and its ground", 0.0);
		Map.TreesDue.Reset();
		TArray<FTrueSquare> Again;
		Map.LayTrueSquares(Squares, Side, Again);
		for (int32 K = 0; K < Squares.Num(); ++K) { Wants(Again[K].Trees == Before[K].Trees && Again[K].Dark.Num() == Before[K].Dark.Num() && Again[K].DarkFaces.Num() == Before[K].DarkFaces.Num(), "without towns the woods are not what they were", K); }
	}

	/** Whether two stretches cross. */
	bool Cross(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FVector2D& D)
	{
		auto Of = [](const FVector2D& P, const FVector2D& Q, const FVector2D& R) { return (Q.X - P.X) * (R.Y - P.Y) - (Q.Y - P.Y) * (R.X - P.X); };
		return Of(A, B, C) * Of(A, B, D) < 0.0 && Of(C, D, A) * Of(C, D, B) < 0.0;
	}

	void Rivers(ACampaignMapActor& Map)
	{
		std::printf("the rivers\n");
		Map.TestLayRivers();
		Finite(Map.TestRivers.Vertices, "a river lies nowhere");
		Finite(Map.TestDamps.Vertices, "a bank lies nowhere");
		Wants(Map.TestRivers.Vertices.Num() == Map.RiverCuts.Num() * 5 && Map.TestDamps.Vertices.Num() == Map.RiverCuts.Num() * 4, "a cross-section is not whole");
		int32 Folded = 0;
		double Least = 1.0e9, Most = 0.0;
		for (int32 K = 0; K < Map.RiverCuts.Num(); ++K)
		{
			const FVector* Cut = &Map.TestRivers.Vertices[K * 5];
			const FVector2D L = Map.WorldToMap(Cut[0]), R = Map.WorldToMap(Cut[4]);
			const double Wide = FVector2D::Distance(L, R);
			Least = FMath::Min(Least, Wide);
			Most = FMath::Max(Most, Wide);
			if (K > 0 && FVector2D::Distance(Map.RiverCuts[K].At, Map.RiverCuts[K - 1].At) < 3.0)
			{
				const FVector* Was = Cut - 5;
				Folded += Cross(Map.WorldToMap(Was[0]), Map.WorldToMap(Was[4]), L, R) ? 1 : 0;
			}
			for (int32 P = 0; P < 5; ++P)
			{
				const FColor& Ink = Map.TestRivers.Colors[K * 5 + P];
				const FLinearColor As = FLinearColor(Ink);
				const FLinearColor Seen(As.R * RiverDayTint().R, As.G * RiverDayTint().G, As.B * RiverDayTint().B);
				Wants(P == 0 || P == 4 || Seen.B > 1.15f * Seen.R, "the water is not blue", Seen.R);
			}
		}
		std::printf("  %d cross-sections, %.2f to %.2f units broad, %d of them folded over the last\n", Map.RiverCuts.Num(), Least, Most, Folded);
		Wants(Folded <= 1, "a river folds over itself", Folded);
		Wants(Least > 0.05 && Most < 3.6, "a river is a hair or a lake", Most);
		// the same ice, laid afresh and a month later
		FColor Was[5], Then[5];
		ACampaignMapActor::RiverCutInks(Map.RiverCuts[40], Was);
		ACampaignMapActor::FRiverCut Icy = Map.RiverCuts[40];
		Icy.Frozen = 1.0f;
		ACampaignMapActor::RiverCutInks(Icy, Then);
		Wants(Then[2].R > Was[2].R + 40 && Then[0].R > Was[0].R + 40, "a frozen river is not pale", Then[2].R);
	}

	/** Europe's own rivers, as the game lays their courses (a line each: how broad, then x and y of every point; its curve and its wander are ACampaignMapActor::BuildWaterways'). */
	void RealRivers(const char* From, ACampaignMapActor& Map)
	{
		std::FILE* In = std::fopen(From, "r");
		Wants(In != nullptr, "no courses of Europe's rivers");
		if (!In) { return; }
		Map.Data.Width = 1491.0;
		Map.Data.Height = 1712.0;
		Map.Terrain.NX = 995;
		Map.Terrain.NY = 1143;
		Map.Terrain.Height.Init(1.0f, 995 * 1143);
		std::vector<char> Line(1 << 20);
		while (std::fgets(Line.data(), static_cast<int>(Line.size()), In))
		{
			char* At = Line.data();
			auto Next = [&At]() { return std::strtod(At, &At); };
			const double Broad = Next();
			const int32 Count = static_cast<int32>(Next());
			TArray<FVector2D> Course;
			for (int32 K = 0; K < Count; ++K) { const double X = Next(), Y = Next(); Course.Add(FVector2D(X, Y)); }
			FLandRiver River;
			for (int32 K = 0; K + 1 < Count; ++K)
			{
				const FVector2D P0 = Course[FMath::Max(K - 1, 0)], P1 = Course[K], P2 = Course[K + 1], P3 = Course[FMath::Min(K + 2, Count - 1)];
				const int32 Steps = FMath::Max(2, FMath::CeilToInt32(FVector2D::Distance(P1, P2) / 2.0));
				for (int32 Step = 0; Step < Steps; ++Step)
				{
					const double T = static_cast<double>(Step) / Steps;
					River.Course.Add((P1 * 2.0 + (P2 - P0) * T + (P0 * 2.0 - P1 * 5.0 + P2 * 4.0 - P3) * (T * T) + (P1 * 3.0 - P0 - P2 * 3.0 + P3) * (T * T * T)) * 0.5);
				}
			}
			River.Course.Add(Course.Last());
			const TArray<FVector2D> Straight = River.Course;
			for (int32 K = 1; K + 1 < Straight.Num(); ++K)
			{
				const double T = static_cast<double>(K) / (Straight.Num() - 1), Turn = 2.0 * UE_DOUBLE_PI;
				const FVector2D Along = (Straight[K + 1] - Straight[K - 1]).GetSafeNormal();
				River.Course[K] = Straight[K] + FVector2D(Along.Y, -Along.X) * ((0.5 * FMath::Sin(T * 7.0 * Turn) + 0.28 * FMath::Sin(T * 17.0 * Turn) + 0.16 * FMath::Sin(T * 31.0 * Turn)) * FMath::Sin(T * UE_DOUBLE_PI));
			}
			Map.Land.Rivers.Add(River);
			Map.TestBroads.Add(Broad);
			Map.RiverBroad.Add(Broad);
		}
		std::fclose(In);
		const double Began = FPlatformTime::Seconds();
		Map.TestLayRivers();
		const double Took = FPlatformTime::Seconds() - Began;
		Finite(Map.TestRivers.Vertices, "a river of Europe lies nowhere");
		int32 Folded = 0;
		for (int32 K = 1; K < Map.RiverCuts.Num(); ++K)
		{
			if (FVector2D::Distance(Map.RiverCuts[K].At, Map.RiverCuts[K - 1].At) > 1.5) { continue; } // (another river)
			const FVector *Cut = &Map.TestRivers.Vertices[K * 5], *Was = Cut - 5;
			if (Cross(Map.WorldToMap(Was[0]), Map.WorldToMap(Was[4]), Map.WorldToMap(Cut[0]), Map.WorldToMap(Cut[4])))
			{
				++Folded;
				std::printf("  folded at %.0f, %.0f\n", Map.RiverCuts[K].At.X, Map.RiverCuts[K].At.Y);
			}
		}
		std::printf("  Europe's %d rivers: %d cross-sections, %d faces of water and %d of damp ground, %d folded, %.0f ms\n", Map.Land.Rivers.Num(), Map.RiverCuts.Num(), Map.TestRivers.Triangles.Num() / 3, Map.TestDamps.Triangles.Num() / 3, Folded, 1000.0 * Took);
		Wants(Folded * 200 < Map.RiverCuts.Num(), "Europe's rivers fold over themselves", Folded);
	}

	/** The rules' provinces, tracks and crossings (a line each: town id x y radius, province id points 0 0 x y .., rail a b x y, crossing a b river x y). */
	bool Net(const char* From, ACampaignMapActor& Map)
	{
		std::FILE* In = std::fopen(From, "r");
		Wants(In != nullptr, "no tracks of Europe");
		if (!In) { return false; }
		struct FProvince { int32 Id = 0; double West = 1.0e9, East = -1.0e9, North = 1.0e9, South = -1.0e9; TArray<FVector2D> Border; };
		TArray<FProvince> Provinces;
		char What[16];
		double N[5];
		while (std::fscanf(In, "%15s %lf %lf %lf %lf", What, &N[0], &N[1], &N[2], &N[3]) == 5)
		{
			const int32 One = static_cast<int32>(N[0]), Other = static_cast<int32>(N[1]);
			if (What[0] == 't')
			{
				FCampaignRegion Region;
				Region.Id = One;
				Region.Center = FVector2D(N[1], N[2]);
				Map.Data.Regions.Add(Region);
				Map.RoofsOf[One] = N[3];
			}
			else if (What[0] == 'p')
			{
				FProvince Province;
				Province.Id = One;
				for (int32 K = 0; K < Other; ++K)
				{
					Wants(std::fscanf(In, "%lf %lf", &N[0], &N[1]) == 2, "a province is not whole");
					Province.Border.Add(FVector2D(N[0], N[1]));
					Province.West = FMath::Min(Province.West, N[0]);
					Province.East = FMath::Max(Province.East, N[0]);
					Province.North = FMath::Min(Province.North, N[1]);
					Province.South = FMath::Max(Province.South, N[1]);
				}
				Provinces.Add(Province);
			}
			else if (What[0] == 'r')
			{
				FLandRail Rail;
				Rail.A = One;
				Rail.B = Other;
				Rail.At = FVector2D(N[2], N[3]);
				Map.Land.Rails.Add(Rail);
			}
			else
			{
				Wants(std::fscanf(In, "%lf", &N[4]) == 1, "a crossing is not whole");
				FLandCrossing Crossing;
				Crossing.A = One;
				Crossing.B = Other;
				Crossing.River = static_cast<int32>(N[2]);
				Crossing.At = FVector2D(N[3], N[4]);
				Map.Land.Crossings.Add(Crossing);
			}
		}
		std::fclose(In);
		Map.Data.Whose = [Provinces](double X, double Y)
		{
			for (const FProvince& Each : Provinces)
			{
				if (X < Each.West || X > Each.East || Y < Each.North || Y > Each.South) { continue; }
				bool bIn = false;
				for (int32 K = 0, Last = Each.Border.Num() - 1; K < Each.Border.Num(); Last = K++)
				{
					const FVector2D &A = Each.Border[K], &B = Each.Border[Last];
					if ((A.Y > Y) != (B.Y > Y) && X < (B.X - A.X) * (Y - A.Y) / (B.Y - A.Y) + A.X) { bIn = !bIn; }
				}
				if (bIn) { return Each.Id; }
			}
			return static_cast<int32>(INDEX_NONE);
		};
		return true;
	}

	/** Every track that lies over water outside the towns has a bridge under it, and every bridge water under it and dry ends. */
	void Bridges(const char* From, ACampaignMapActor& Map)
	{
		std::printf("the bridges\n");
		if (!Net(From, Map)) { return; }
		const TArray<FLandRail> Were = Map.Land.Rails;
		const TArray<FLandCrossing> Ruled = Map.Land.Crossings;
		Map.SeatBridges();
		auto Depth = [&Map](const FVector2D& At) // (how far inside the water, less than nothing beside it)
		{
			double Most = -1.0e9;
			for (int32 River = 0; River < Map.RiverPaths.Num(); ++River)
			{
				const TArray<FVector2D>& Path = Map.RiverPaths[River];
				for (int32 K = 0; K + 1 < Path.Num(); ++K)
				{
					if (FMath::Abs(Path[K].X - At.X) > 6.0 || FMath::Abs(Path[K].Y - At.Y) > 6.0) { continue; }
					Most = FMath::Max(Most, 0.5 * (Map.RiverHalf[River][K] + Map.RiverHalf[River][K + 1]) - TheaterMapBridges::Apart(At.X, At.Y, At.X, At.Y, Path[K].X, Path[K].Y, Path[K + 1].X, Path[K + 1].Y));
				}
			}
			return Most;
		};
		auto Off = [](const FVector2D& At, const ACampaignMapActor::FDrawnBridge& Bridge) { return TheaterMapBridges::Apart(At.X, At.Y, At.X, At.Y, Bridge.From.X, Bridge.From.Y, Bridge.To.X, Bridge.To.Y); };
		double Long = 0.0, Moved = 0.0;
		int32 Close = 0, Over = 0;
		for (int32 K = 0; K < Map.DrawnBridges.Num(); ++K)
		{
			const ACampaignMapActor::FDrawnBridge& One = Map.DrawnBridges[K];
			const FVector2D Middle = (One.From + One.To) * 0.5;
			double Wet = -1.0e9;
			for (int32 Part = 1; Part < 40; ++Part) { Wet = FMath::Max(Wet, Depth(FMath::Lerp(One.From, One.To, Part / 40.0))); }
			Wants(Wet > 0.0, "a bridge stands on dry land", K);
			auto Under = [&Map](const FVector2D& At) { const int32 Here = Map.Data.FindRegionAt(At.X, At.Y); return Here != INDEX_NONE && FVector2D::Distance(At, Map.Data.Regions[Here].Center) < 0.62 * Map.TownRadius(Here); };
			Wants((Depth(One.From) < 0.05 || Under(One.From)) && (Depth(One.To) < 0.05 || Under(One.To)), "a bridge ends in the water", FMath::Max(Depth(One.From), Depth(One.To)));
			if (FVector2D::Distance(One.From, One.To) > 9.0) { std::printf("  a long one: %.1f units at %.0f, %.0f\n", FVector2D::Distance(One.From, One.To), Middle.X, Middle.Y); }
			Long = FMath::Max(Long, FVector2D::Distance(One.From, One.To));
			for (int32 Other = K + 1; Other < Map.DrawnBridges.Num(); ++Other)
			{
				const ACampaignMapActor::FDrawnBridge& Two = Map.DrawnBridges[Other];
				const double Near = TheaterMapBridges::Apart(One.From.X, One.From.Y, One.To.X, One.To.Y, Two.From.X, Two.From.Y, Two.To.X, Two.To.Y);
				if (Near < 0.9) { ++Close; std::printf("  two bridges %.2f apart at %.0f, %.0f\n", Near, Middle.X, Middle.Y); }
			}
			for (const FLandRail& Rail : Map.Land.Rails)
			{
				const FVector2D Stops[3] = { Map.Data.Regions[Rail.A].Center, Rail.At, Map.Data.Regions[Rail.B].Center };
				for (int32 Leg = 0; !One.bRail && Leg < 2; ++Leg)
				{
					if (TheaterMapBridges::Apart(One.From.X, One.From.Y, One.To.X, One.To.Y, Stops[Leg].X, Stops[Leg].Y, Stops[Leg + 1].X, Stops[Leg + 1].Y) < 0.3)
					{
						++Over;
						std::printf("  the road's bridge from %d to %d at %.0f, %.0f lies on the track from %d to %d\n", Map.Land.Crossings[One.Crossing].A, Map.Land.Crossings[One.Crossing].B, Middle.X, Middle.Y, Rail.A, Rail.B);
					}
				}
			}
		}
		int32 Bare = 0, BareWas = 0, Looked = 0;
		for (int32 R = 0; R < Map.Land.Rails.Num(); ++R)
		{
			for (int32 Now = 0; Now < 2; ++Now)
			{
				const FLandRail& Rail = Now == 1 ? Map.Land.Rails[R] : Were[R];
				const FVector2D Stops[3] = { Map.Data.Regions[Rail.A].Center, Rail.At, Map.Data.Regions[Rail.B].Center };
				for (int32 Leg = 0; Leg < 2; ++Leg)
				{
					const int32 Steps = FMath::CeilToInt32(FVector2D::Distance(Stops[Leg], Stops[Leg + 1]) / 0.25);
					for (int32 K = 0; K <= Steps; ++K)
					{
						const FVector2D At = FMath::Lerp(Stops[Leg], Stops[Leg + 1], static_cast<double>(K) / FMath::Max(Steps, 1));
						const int32 Here = Map.Data.FindRegionAt(At.X, At.Y);
						if (Here == INDEX_NONE || FVector2D::Distance(At, Map.Data.Regions[Here].Center) < 0.62 * Map.TownRadius(Here) + 0.6 || Depth(At) < 0.05) { continue; }
						if (Now == 0) { BareWas += Ruled.ContainsByPredicate([&At](const FLandCrossing& C) { return FVector2D::Distance(C.At, At) < 2.0; }) ? 0 : 1; continue; }
						++Looked;
						const bool bCarried = Map.DrawnBridges.ContainsByPredicate([&](const ACampaignMapActor::FDrawnBridge& B) { return B.bRail && Off(At, B) < 0.12; });
						if (!bCarried && Bare++ < 5) { std::printf("  a track over open water at %.1f, %.1f (%d to %d)\n", At.X, At.Y, Rail.A, Rail.B); }
					}
				}
			}
			Moved = FMath::Max(Moved, FVector2D::Distance(Were[R].At, Map.Land.Rails[R].At));
		}
		int32 Dry = 0;
		double Farthest = 0.0;
		for (int32 K = 0; K < Ruled.Num(); ++K)
		{
			Dry += Depth(Ruled[K].At) < 0.0 ? 1 : 0;
			Farthest = FMath::Max(Farthest, FVector2D::Distance(Ruled[K].At, Map.Land.Crossings[K].At));
			if (FVector2D::Distance(Ruled[K].At, Map.Land.Crossings[K].At) > 12.0) { std::printf("  the crossing from %d to %d is moved %.1f, to %.0f, %.0f (%s)\n", Ruled[K].A, Ruled[K].B, FVector2D::Distance(Ruled[K].At, Map.Land.Crossings[K].At), Map.Land.Crossings[K].At.X, Map.Land.Crossings[K].At.Y, Map.DrawnBridges.ContainsByPredicate([K](const ACampaignMapActor::FDrawnBridge& B) { return B.Crossing == K && B.bRail; }) ? "rail" : "road"); }
			Wants(Depth(Map.Land.Crossings[K].At) > -1.5, "one of the rules' crossings lies on dry land", K);
		}
		Map.ShownDown.Add(Map.DrawnBridges.Num() > 0 ? Map.DrawnBridges[0].Crossing : 0);
		FMiniatureMesh Model;
		Map.StandBridges(Model);
		Finite(Model.Vertices, "a bridge stands nowhere");
		std::printf("  %d of %d crossings stood on dry land; %d of %d looks at a track over water find no bridge (%d before); the longest is %.1f, a crossing moved %.1f at most and a track's bend %.1f; %d faces\n", Dry, Ruled.Num(), Bare, Looked, BareWas, Long, Farthest, Moved, Model.Triangles.Num() / 3);
		Wants(Bare == 0, "a track runs over water without a bridge", Bare);
		Wants(Over == 0, "a road's bridge lies across a track", Over);
		Wants(Close == 0, "two bridges stand in each other", Close);
	}

	/** A town that smokes, a wrecked prize that burns, wrecks, a siege, a ship going down, a battle; an army behind a chimney. */
	void Scene(ACampaignMapActor& Map)
	{
		Map.BillowMesh = new UProceduralMeshComponent;
		for (int32 K = 0; K < 9; ++K) { Map.TestChimneys.Add(FVector(-260.0 + 60.0 * (K % 3), -420.0 + 55.0 * (K / 3), 22.0)); }
		Map.PrizeFires.Add(FVector(0.0, 0.0, 6.0));
		Map.Smoulders.Add(FVector(-120.0, 230.0, 3.0));
		Map.SiegeFires.Add(FVector(210.0, 330.0, 20.0));
		ACampaignMapActor::FSinkingShip Ship;
		Ship.At = FVector(-330.0, 420.0, 0.0);
		Ship.High = 34.0;
		Ship.Long = 150.0;
		Ship.T = 0.4;
		Map.SinkingShips.Add(Ship);
		AArmyPiece* Army = new AArmyPiece;
		Army->At = FVector(260.0, -330.0, 5.0);
		Map.Pieces.Add(Army);
		const double Pitch = 0.75, Far = 1500.0;
		Map.TestEye = FVector(-Far * std::cos(Pitch), 0.0, Far * std::sin(Pitch));
		Map.TestUp = FVector(std::sin(Pitch), 0.0, std::cos(Pitch));
	}

	void Smoke()
	{
		std::printf("the smoke\n");
		ACampaignMapActor Map;
		Scene(Map);
		int32 Most = 0, Drawn = 0, Before = 0;
		double Jump = 0.0;
		const double Began = FPlatformTime::Seconds();
		const int32 Frames = 1200;
		double WasAll = 0.0;
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Map.TestNow = 500.0 + Frame / 60.0;
			if (Frame == 300)
			{
				ACampaignMapActor::FBattleSmoke Battle;
				Battle.Where = FVector(120.0, 60.0, 4.0);
				Battle.Began = Map.TestNow;
				Map.Battles.Add(Battle);
			}
			Map.TestSmoke(1500.0f, FVector(0.0, 0.0, 0.0));
			const UProceduralMeshComponent::FSection& One = Map.BillowMesh->Sections.at(0);
			Finite(One.Points, "a billow hangs nowhere");
			Drawn = 0;
			double All = 0.0;
			for (int32 K = 0; K < One.Points.Num(); K += 4)
			{
				if (One.Colours[K].A == 0) { continue; }
				++Drawn;
				All += One.Colours[K].A / 255.0 * (One.Points[K + 1] - One.Points[K]).Size() * (One.Points[K + 3] - One.Points[K]).Size();
				Wants(One.Places[K].X >= 0.0 && One.Places[K + 2].X <= 1.0 && One.Places[K + 2].Y <= 1.0, "a billow is no picture of the sheet");
			}
			if (Frame > 0 && Frame < 290) { Jump = FMath::Max(Jump, FMath::Abs(All - WasAll) / WasAll); }
			WasAll = All;
			Most = FMath::Max(Most, Drawn);
			if (Frame == 299) { Before = Drawn; }
		}
		std::printf("  %d billows for the scene, %d at the battle's worst, %.3f ms a frame, its mass moves by %.2f%% from frame to frame at the most, %d meshes made\n", Before, Most, 1000.0 * (FPlatformTime::Seconds() - Began) / Frames, 100.0 * Jump, Map.BillowMesh->Made);
		Wants(Most < 1200, "more billows than a scene should need", Most);
		Wants(Jump < 0.03, "the smoke flickers", Jump);
		Wants(Map.BillowMesh->Made < 8, "the smoke's mesh is made over and over", Map.BillowMesh->Made);
		Wants(Map.Discs.Num() < 12, "discs are still drawn beside the billows", Map.Discs.Num());
		// from high up a few hundred chimneys are few and faint, and nothing breaks
		for (int32 K = 0; K < 400; ++K) { Map.TestChimneys.Add(FVector(K * 40.0 - 8000.0, 600.0 * std::sin(K), 20.0)); }
		Map.TestEye = FVector(-4000.0, 0.0, 9000.0);
		Map.TestSmoke(9800.0f, FVector(0.0, 0.0, 0.0));
		std::printf("  with 400 chimneys from high up: %d corners in the mesh\n", Map.BillowMesh->Sections.at(0).Points.Num());
		// nothing burns: the mesh is put away
		ACampaignMapActor Calm;
		Calm.BillowMesh = new UProceduralMeshComponent;
		Calm.TestSmoke(1500.0f, FVector(0.0, 0.0, 0.0));
		Wants(!Calm.BillowMesh->bShown, "smoke with nothing that burns");
		// and without its material the old puffs are drawn
		bMaterialsMade = false;
		const int32 Said = Warned;
		ACampaignMapActor Bare;
		Scene(Bare);
		Bare.TestSmoke(1500.0f, FVector(0.0, 0.0, 0.0));
		Wants(Bare.Discs.Num() > 60 && Bare.BillowMesh->Sections.empty(), "without the material there is no smoke at all", Bare.Discs.Num());
		Wants(Warned == Said + 1, "a missing material is not told", Warned - Said);
		Warned = Said;
		bMaterialsMade = true;
	}
}

int main(int Count, char** Said)
{
	if (Count == 3 && std::string(Said[1]) == "land")
	{
		ACampaignMapActor Map;
		Country(Map);
		Map.TestLayRivers();
		TArray<FIntPoint> Squares;
		for (int32 J = 0; J < 6; ++J) { for (int32 I = 0; I < 6; ++I) { Squares.Add(FIntPoint(I, J)); } }
		TArray<FTrueSquare> Laid;
		Map.LayTrueSquares(Squares, 40.0, Laid);
		std::FILE* Out = std::fopen(Said[2], "w");
		auto Face = [Out](const char* What, const TArray<FVector>& Points, const TArray<FColor>& Inks, const TArray<int32>& Faces)
		{
			for (int32 F = 0; F + 2 < Faces.Num(); F += 3)
			{
				std::fprintf(Out, "%s", What);
				for (int32 P = 0; P < 3; ++P)
				{
					const FVector& At = Points[Faces[F + P]];
					const FColor& Ink = Inks[Faces[F + P]];
					std::fprintf(Out, " %.2f %.2f %.2f %d %d %d %d", At.X, At.Y, At.Z, Ink.R, Ink.G, Ink.B, Ink.A);
				}
				std::fprintf(Out, "\n");
			}
		};
		TArray<FVector> Ground;
		TArray<FColor> GroundInk;
		TArray<int32> GroundFaces;
		for (int32 J = 0; J < 161; ++J)
		{
			for (int32 I = 0; I < 161; ++I)
			{
				Ground.Add(Map.MapToWorld(I * 1.5, J * 1.5, Map.Terrain.Height[J * 161 + I]));
				GroundInk.Add(Map.Terrain.Height[J * 161 + I] > 0.0f ? FColor(92, 92, 62) : FColor(48, 66, 78));
				if (I < 160 && J < 160) { const int32 A = J * 161 + I; GroundFaces.Append({ A, A + 161, A + 1, A + 1, A + 161, A + 162 }); }
			}
		}
		Face("ground", Ground, GroundInk, GroundFaces);
		Face("dark", Map.TestDamps.Vertices, Map.TestDamps.Colors, Map.TestDamps.Triangles);
		Face("water", Map.TestRivers.Vertices, Map.TestRivers.Colors, Map.TestRivers.Triangles);
		for (const FTrueSquare& One : Laid) { Face("dark", One.Dark, One.DarkPaint, One.DarkFaces); }
		for (const FTrueSquare& One : Laid)
		{
			for (int32 K = 0; K < One.Trees * 4; K += 4)
			{
				std::fprintf(Out, "tree %.2f %.2f %.2f %.3f %.3f %.6f %.6f %.6f %.6f %d %d %d\n", One.Points[K].X, One.Points[K].Y, One.Points[K].Z, One.Corner[K + 2].X, One.Corner[K + 2].Y, One.Sheet[K].X, One.Sheet[K + 2].Y, One.Sheet[K + 2].X, One.Sheet[K].Y, One.Paint[K].R, One.Paint[K].G, One.Paint[K].B);
			}
		}
		std::fclose(Out);
		std::vector<uint8_t> Sheet(static_cast<size_t>(TheaterMapCrowns::SheetSide) * TheaterMapCrowns::SheetSide * 4);
		for (int32 Cell = 0; Cell < TheaterMapCrowns::Across * TheaterMapCrowns::Down; ++Cell) { TheaterMapCrowns::PaintCell(Cell, Sheet); }
		std::FILE* Picture = std::fopen((std::string(Said[2]) + ".sheet").c_str(), "wb");
		std::fwrite(Sheet.data(), 1, Sheet.size(), Picture);
		std::fclose(Picture);
		return 0;
	}
	if (Count == 7 && std::string(Said[1]) == "bridges")
	{
		ACampaignMapActor Map;
		RealRivers(Said[2], Map);
		if (!Net(Said[3], Map)) { return 1; }
		Map.SeatBridges();
		const FVector2D Place(std::atof(Said[4]), std::atof(Said[5]));
		std::FILE* Out = std::fopen(Said[6], "w");
		const FVector Here = Map.MapToWorld(Place.X, Place.Y);
		auto Face = [&](const char* What, const TArray<FVector>& Points, const TArray<FColor>& Inks, const TArray<int32>& Faces)
		{
			for (int32 F = 0; F + 2 < Faces.Num(); F += 3)
			{
				if (FVector::DistSquared2D(Points[Faces[F]], Here) > 900.0 * 900.0) { continue; }
				std::fprintf(Out, "%s", What);
				for (int32 P = 0; P < 3; ++P)
				{
					const FVector& At = Points[Faces[F + P]];
					const FColor& Ink = Inks[Faces[F + P]];
					std::fprintf(Out, " %.2f %.2f %.2f %d %d %d %d", At.X - Here.X, At.Y - Here.Y, At.Z, Ink.R, Ink.G, Ink.B, Ink.A);
				}
				std::fprintf(Out, "\n");
			}
		};
		const TArray<FColor> Earth = { FColor(92, 92, 62), FColor(92, 92, 62), FColor(92, 92, 62), FColor(92, 92, 62) };
		for (int32 Tile = 0; Tile < 400; ++Tile)
		{
			const FVector Corner = Here + FVector(-800.0 + 80.0 * (Tile % 20), -800.0 + 80.0 * (Tile / 20), 10.0);
			Face("ground", { Corner, Corner + FVector(80.0, 0.0, 0.0), Corner + FVector(80.0, 80.0, 0.0), Corner + FVector(0.0, 80.0, 0.0) }, Earth, { 0, 1, 2, 0, 2, 3 });
		}
		Face("dark", Map.TestDamps.Vertices, Map.TestDamps.Colors, Map.TestDamps.Triangles);
		Face("water", Map.TestRivers.Vertices, Map.TestRivers.Colors, Map.TestRivers.Triangles);
		FMiniatureMesh Model;
		for (const FLandRail& Rail : Map.Land.Rails)
		{
			const FVector2D Stops[3] = { Map.Data.Regions[Rail.A].Center, Rail.At, Map.Data.Regions[Rail.B].Center };
			for (int32 Leg = 0; Leg < 2; ++Leg)
			{
				const FVector A = Map.SurfacePointOver(Stops[Leg].X, Stops[Leg].Y, 0.155), B = Map.SurfacePointOver(Stops[Leg + 1].X, Stops[Leg + 1].Y, 0.155);
				Model.Box((A + B) * 0.5, FVector((B - A).Size(), 2.8, 0.1), FLinearColor(FColor(52, 38, 30)), FMath::RadiansToDegrees(FMath::Atan2(B.Y - A.Y, B.X - A.X)));
			}
		}
		for (const FCampaignRegion& Region : Map.Data.Regions) { Model.Box(Map.SurfacePointOver(Region.Center.X, Region.Center.Y, 0.0), FVector(14.0, 14.0, 20.0) , FLinearColor(FColor(130, 80, 66))); }
		int32 Down = INDEX_NONE;
		double Least = 1.0e9;
		for (const ACampaignMapActor::FDrawnBridge& One : Map.DrawnBridges) { if (One.Crossing != INDEX_NONE && One.bRail && FVector2D::Distance(One.From, Place) < Least && std::getenv("BLOWN")) { Least = FVector2D::Distance(One.From, Place); Down = One.Crossing; } }
		Map.ShownDown.Add(Down);
		Map.StandBridges(Model);
		Face("ground", Model.Vertices, Model.Colors, Model.Triangles);
		std::fclose(Out);
		return 0;
	}
	if (Count == 4 && std::string(Said[1]) == "smoke")
	{
		ACampaignMapActor Map;
		Scene(Map);
		Map.TestNow = 500.0 + std::atof(Said[3]);
		ACampaignMapActor::FBattleSmoke Battle;
		Battle.Where = FVector(120.0, 60.0, 4.0);
		Battle.Began = Map.TestNow - 7.0;
		Map.Battles.Add(Battle);
		Map.TestSmoke(1500.0f, FVector(0.0, 0.0, 0.0));
		std::FILE* Out = std::fopen(Said[2], "w");
		const UProceduralMeshComponent::FSection& One = Map.BillowMesh->Sections.at(0);
		std::fprintf(Out, "eye %f %f %f %f %f %f\n", Map.TestEye.X, Map.TestEye.Y, Map.TestEye.Z, Map.TestUp.X, Map.TestUp.Y, Map.TestUp.Z);
		for (const ACampaignMapActor::FDisc& Disc : Map.Discs) { std::fprintf(Out, "disc %f %f %f %f %f %f %f %f\n", Disc.At.X, Disc.At.Y, Disc.At.Z, Disc.Radius, Disc.Ink.R, Disc.Ink.G, Disc.Ink.B, Disc.Ink.A); }
		for (int32 K = 0; K < One.Points.Num(); K += 4)
		{
			if (One.Colours[K].A == 0) { continue; }
			std::fprintf(Out, "billow");
			for (int32 P = 0; P < 4; ++P) { std::fprintf(Out, " %f %f %f", One.Points[K + P].X, One.Points[K + P].Y, One.Points[K + P].Z); }
			std::fprintf(Out, " %f %f %d %d %d %d\n", One.Places[K].X, One.Places[K].Y, One.Colours[K].R, One.Colours[K].G, One.Colours[K].B, One.Colours[K].A);
		}
		std::fclose(Out);
		std::vector<uint8_t> Sheet(static_cast<size_t>(TheaterMapSmoke::Across * TheaterMapSmoke::CellSide) * TheaterMapSmoke::Down * TheaterMapSmoke::CellSide * 4);
		for (int32 Cell = 0; Cell < TheaterMapSmoke::Across * TheaterMapSmoke::Down; ++Cell) { TheaterMapSmoke::PaintCell(Cell, Sheet); }
		std::FILE* Picture = std::fopen((std::string(Said[2]) + ".sheet").c_str(), "wb");
		std::fwrite(Sheet.data(), 1, Sheet.size(), Picture);
		std::fclose(Picture);
		return 0;
	}
	Sheets();
	std::printf("the woods\n");
	ACampaignMapActor Map;
	Country(Map);
	Map.bTrueWoods = true;
	Planted(Map, false);
	Rivers(Map);
	if (Count == 3)
	{
		ACampaignMapActor Europe;
		RealRivers(Said[1], Europe);
		Bridges(Said[2], Europe);
	}
	Towns(Map);
	std::printf("the woods again\n");
	Planted(Map, true);
	Map.TreeLook = 4;
	Map.WinterHard = 1.0f;
	Planted(Map, true);
	Smoke();
	if (Warned > 0)
	{
		std::printf("  FAULT: the game's code warned %d times\n", Warned);
		Faults += Warned;
	}
	std::printf("%d faults\n", Faults);
	return Faults > 0 ? 1 : 0;
}
