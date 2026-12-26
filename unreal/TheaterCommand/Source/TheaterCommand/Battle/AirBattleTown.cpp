// The target seen close (release 2, the row "flySharpTown"; AIR-SCENE.md item 154). 24 December 2026, the Mac's own pictures of
// Bremen: seen through the bomb aimer's sight, and again as the camera looks back at the fires, the city was one painted point
// for every 8 m of it, a blur with flames on it. Its middle, 4 km square round the aim, is painted once more at 2 m a point,
// where each house has its roof, its yard and its shadow (AirLand::TownFrame), and laid over the rest.
//  - TownStep, each frame until it lies: asked for once the country is laid and the take-off's field is done with, so that
//    neither waits for it; painted on the painters' own threads (Battle/AirBands.h); laid.
//  - TownScar: the bombs' craters. CityFires (AirBattleCity.cpp) burns its houses one by one (Battle/AirCityHouses).
// Its fourth byte is a light of its own, for the fires in the houses: the material M_AirTown (Tools/build_content.py) shows it.
// Looks only: nothing the rules count reads any of it. Off (-TheaterAirNoSharpTown), nothing here runs.

#include "Battle/AirBattle.h"

#include "Async/Async.h"
#include "Battle/AirBands.h"
#include "Battle/AirBattleLand.h"
#include "Battle/AirBattleState.h"
#include "Battle/AirGround.h"
#include "Battle/AirShore.h"
#include "Battle/AirStage.h"
#include "Campaign/CampaignTextures.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TheaterCommand.h"

#include <vector>

/** How far past the paint's own white a burning house shines (the kit's flames, beside it, burn at picture.lit_gain). */
static TAutoConsoleVariable<float> TownFire(TEXT("tc.Battle.TownFire"), 2.5f,
	TEXT("How brightly the houses of a bombed city glow on the target's close picture (the row flySharpTown)."));

/** The smaller copies a crater or a fire is sent to: down to 64 m a point, as the near picture's (UpdateBoxAll). */
static constexpr int32 TownCopies = 5;

/** Metres it lies over the country's own sheet: under anything that stands there, and clear of it in the depth's own steps. */
static constexpr double TownOver = 0.6;

bool AAirBattle::TownLies() const
{
	return TownPicture && TownMade.IsValid() && TownMade->Near.Num() == TownMade->Frame.W * TownMade->Frame.H && TownMade->High.Num() == TownMade->Near.Num();
}

UMaterialInstanceDynamic* AAirBattle::TownInkOf(UTexture2D* Picture)
{
	UMaterialInterface* Own = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_AirTown.M_AirTown"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Cloth = Own ? Own : LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Flag.M_Flag"));
	if (!Cloth)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Ink = UMaterialInstanceDynamic::Create(Cloth, this);
	Ink->SetTextureParameterValue(TEXT("Flag"), Picture);
	Ink->SetScalarParameterValue(TEXT("Roughness"), 0.92f);
	if (Own)
	{
		Ink->SetScalarParameterValue(TEXT("Fire"), TownFire.GetValueOnGameThread());
		return Ink;
	}
	// (LayLand's: no light of its own. A burning house is then only as bright as the sun makes its orange)
	Ink->SetScalarParameterValue(TEXT("Glow"), 0.0f);
	Ink->SetScalarParameterValue(TEXT("Fade"), 0.0f);
	Ink->SetScalarParameterValue(TEXT("Drain"), 0.0f);
	Ink->SetScalarParameterValue(TEXT("Veiled"), 0.0f);
	return Ink;
}

void AAirBattle::TownStep()
{
	FAirBattleState& S = *State;
	if (!S.bSharpTown || S.bTownGone || TownPicture)
	{
		return;
	}
	const bool bPictures = !ShotFolder.IsEmpty(); // (a picture run waits for it, so that every picture has it)
	if (!TownMade.IsValid())
	{
		if (LandPainting.IsValid() || !LandMade.IsValid() || !LandMade->Painter || LandMade->Frames.empty() || LandPictures.Num() == 0
			|| (Stage && Stage->HasGround()) || (!bPictures && !bHomeDone && (!HomeMade.IsValid() || HomeMaking())))
		{
			return;
		}
		AirLand::Place P;
		P.AimX = S.Board.TargetX;
		P.AimY = S.Board.TargetY;
		if (OnHarbour())
		{
			// (item 219: round the quay, half town and half shore, not round the middle of the anchorage, all water)
			P.AimX = (S.Board.Port.Quay[0].first + S.Board.Port.Quay[1].first) * 0.5;
			P.AimY = (S.Board.Port.Quay[0].second + S.Board.Port.Quay[1].second) * 0.5;
		}
		const FVector Sun = TowardSun();
		TownMade = MakeShared<FAirTownMade, ESPMode::ThreadSafe>();
		TownMade->Frame = AirLand::TownFrame(P);
		TownMade->SunX = Sun.Y;
		TownMade->SunY = Sun.X;
		TownMade->Asked = FPlatformTime::Seconds();
		TownPainting = AirBands::Aside([Made = TownMade, Land = LandMade]()
		{
			const double Began = FPlatformTime::Seconds();
			const AirLand::Painter& Painter = *Land->Painter;
			const AirLand::Frame& F = Made->Frame;
			const int32 Many = F.W * F.H;
			std::vector<uint8_t> Rgba(static_cast<size_t>(Many) * 4);
			std::vector<float> Heights(static_cast<size_t>(Many));
			AirBands::Rows(F.H, AirBands::PaintEach, EParallelForFlags::BackgroundPriority, [&](int32 Row0, int32 Row1) { Painter.PaintRows(F, Row0, Row1, Rgba.data(), Heights.data()); });
			AirBands::Rows(F.H, AirBands::ShadeEach, EParallelForFlags::BackgroundPriority, [&](int32 Row0, int32 Row1) { Painter.ShadeRows(F, Row0, Row1, Rgba.data(), Heights.data()); });
			TArray<FColor> Pixels;
			Pixels.SetNumUninitialized(Many);
			Made->High.SetNumUninitialized(Many);
			for (int32 I = 0; I < Many; ++I)
			{
				const uint8_t* C = &Rgba[static_cast<size_t>(I) * 4];
				Pixels[I] = FColor(C[0], C[1], C[2], 255);
				Made->High[I] = static_cast<uint8>(FMath::Clamp(Heights[static_cast<size_t>(I)], 0.0f, 255.0f));
			}
			CampaignTextures::MakeLevels(F.W, F.H, Pixels, true, Made->Levels, true, AirBands::Spread());
			Made->Seconds = FPlatformTime::Seconds() - Began;
		});
	}
	if (!TownPainting.IsValid() || (!bPictures && !TownPainting.IsReady()))
	{
		return;
	}
	TownPainting.Wait();
	TownPainting = TFuture<void>();

	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_LayTown);
	FAirTownMade& Made = *TownMade;
	const AirLand::Frame& F = Made.Frame;
	// (what burns already burns on the country's own picture, and would be covered)
	if (S.CityBlaze.Count() > 0)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the target's close picture came after the first fires (%.1f s after it was asked for): left out."), FPlatformTime::Seconds() - Made.Asked);
		S.bTownGone = true;
		TownMade.Reset();
		return;
	}
	UTexture2D* Picture = CampaignTextures::CreateFromLevels(Made.Levels, false, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("AirTownPicture")), false, true);
	UMaterialInstanceDynamic* Ink = Picture ? TownInkOf(Picture) : nullptr;
	if (!Ink)
	{
		S.bTownGone = true;
		TownMade.Reset();
		return;
	}
	// (the country's near sheet's own cells, so that it lies the same distance over it everywhere: LayLand)
	const AirGround::BoardLand Heights(S.Board.Land);
	const double Cell = 512.0;
	const int32 NX = FMath::Max(1, FMath::RoundToInt((F.X1() - F.X0) / Cell)), NY = FMath::Max(1, FMath::RoundToInt((F.Y1() - F.Y0) / Cell));
	TArray<FVector> Points, Normals;
	TArray<FVector2D> Uv;
	TArray<FColor> Colours;
	TArray<int32> Triangles;
	const FVector Faces = LandNormal(); // (lit as the country it lies on)
	const bool bCut = OnHarbour(); // (its water is the stage's: the sheet ends at the shore, AirBattleHarbour.cpp)
	if (bCut)
	{
		CutToCoast({ F.X0, F.Y0, F.X1(), F.Y1() }, nullptr, Cell, AirGround::BoardLand::LandHigh + TownOver, Points, Triangles, Uv);
		Normals.Init(Faces, Points.Num());
		Colours.Init(FColor::White, Points.Num());
	}
	for (int32 J = 0; !bCut && J <= NY; ++J)
	{
		for (int32 I = 0; I <= NX; ++I)
		{
			const double X = F.X0 + (F.X1() - F.X0) * I / NX, Y = F.Y0 + (F.Y1() - F.Y0) * J / NY;
			Points.Add(World(X, Y, (Heights.IsEmpty() ? AirGround::BoardLand::LandHigh : Heights.At(X, Y)) + TownOver));
			Uv.Add(FVector2D((X - F.X0) / (F.X1() - F.X0), (F.Y1() - Y) / (F.Y1() - F.Y0)));
			Normals.Add(Faces);
			Colours.Add(FColor::White);
		}
	}
	auto Up = [&Points, &Triangles](int32 A, int32 B, int32 C)
	{
		const FVector Facing = (Points[B] - Points[C]) ^ (Points[A] - Points[C]);
		Triangles.Append(Facing.Z >= 0.0 ? TArray<int32>{ A, B, C } : TArray<int32>{ A, C, B });
	};
	for (int32 J = 0; !bCut && J < NY; ++J)
	{
		for (int32 I = 0; I < NX; ++I)
		{
			const int32 A = J * (NX + 1) + I;
			Up(A, A + 1, A + NX + 2);
			Up(A, A + NX + 2, A + NX + 1);
		}
	}
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, MakeUniqueObjectName(this, UProceduralMeshComponent::StaticClass(), TEXT("AirTownSheet")));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->RegisterComponent();
	Mesh->CreateMeshSection(0, Points, Triangles, Normals, Uv, Colours, TArray<FProcMeshTangent>(), false);
	Mesh->SetMaterial(0, Ink);
	Ground.Add(Mesh);
	TownPicture = Picture;
	TownInk = Ink;
	Made.Near = MoveTemp(Made.Levels.Each[0]);
	Made.Levels = CampaignTextures::FLevels();
	UE_LOG(LogTheater, Display, TEXT("Air battle: the target seen close (flySharpTown): %.1f km square at %.0f m a point, painted aside in %.2f s, laid %.2f s after it was asked for%s."),
		(F.X1() - F.X0) / 1000.0, F.Step, Made.Seconds, FPlatformTime::Seconds() - Made.Asked,
		Ink->GetBaseMaterial() && Ink->GetBaseMaterial()->GetName() == TEXT("M_AirTown") ? TEXT("") : TEXT("; M_AirTown is missing (run Tools/build_content.sh), so burning houses give no light"));
	// (the bombs that fell while it was painted)
	const TArray<FVector> Struck = MoveTemp(S.TownStruck);
	S.TownStruck.Empty();
	for (const FVector& Bomb : Struck)
	{
		TownScar(Bomb.X, Bomb.Y, Bomb.Z);
	}
}

void AAirBattle::TownSend(const int Box[4])
{
	if (Box[0] <= Box[2] && Box[1] <= Box[3])
	{
		CampaignTextures::UpdateBoxAll(TownPicture, TownMade->Near, Box[0], Box[1], Box[2], Box[3], TownCopies);
	}
}

void AAirBattle::TownScar(double X, double Y, double Kilograms)
{
	FAirBattleState& S = *State;
	if (!S.bSharpTown || S.bTownGone)
	{
		return;
	}
	if (!TownLies())
	{
		S.TownStruck.Add(FVector(X, Y, Kilograms));
		return;
	}
	if (TownMade->Frame.Holds(X, Y))
	{
		int Box[4] = { 1, 0, 0, 0 };
		LandMade->Painter->Scar(TownMade->Frame, X, Y, Kilograms, reinterpret_cast<uint8_t*>(TownMade->Near.GetData()), true, Box);
		TownSend(Box);
	}
}
