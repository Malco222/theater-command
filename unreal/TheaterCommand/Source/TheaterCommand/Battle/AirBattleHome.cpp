// The home field under the opening's take-off (AIR-SCENE.md item 121, the row flyClimbShot). 23 December 2026, the Mac's
// own pictures of that shot at Bremen: eight Fw 190s over nearly black, smeared ground, no airfield. Three things were
// wrong, and are mended here for that one shot:
//  - the field lay under the day's cloud deck, whose shade leaves a sixth of the sun: HomeSun opens a gap over it, as a
//    broken deck has, and the sun comes down on the field and nowhere else;
//  - the country out there is a picture of 24 or 96 m a point: three finer ones are painted round where the shot looks;
//  - nothing was ever built there: Battle/AirField lays the runway and all that stands on the field and round it.
// Painted and built on the painters' threads once the battle's own ground is laid (some 9 s into the opening on the Mac;
// the shot begins some 17 s in), then laid a piece a frame, out of sight; shown with the shot and gone once the eye has
// glided off to the battle. Not ready when the shot is due, the shot before it stands on its last picture up to 3 s for it
// (AirDesk::Flyover::Clock); not ready then, it is left out whole: the shot is then as it was, and the log says so.
// The row flyHomeField, "An airfield under the take-off" (off for a run: -TheaterAirNoHomeField).
// A battle fought over a stage (Oahu) had none till item 142: its land is a mesh made to be seen from the raid's height, no
// painter's picture. Battle/AirStageLand paints that same land from close to and lays the field on its slopes; the stage's
// own bare runway there is left out while the field shows. A stage's field that does not lie on land wide and even enough
// is left out.

#include "Battle/AirBattle.h"

#include "Async/Async.h"
#include "Battle/AirBands.h"
#include "Battle/AirBattleLand.h"
#include "Battle/AirBattleState.h"
#include "Battle/AirField.h"
#include "Battle/AirGround.h"
#include "Battle/AirSky.h"
#include "Battle/AirStage.h"
#include "Battle/AirStageLand.h"
#include "Campaign/CampaignTextures.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TheaterCommand.h"

#include <cmath>
#include <memory>
#include <string>
#include <vector>

/** The field as it is painted and built aside, ready to be laid. */
struct FAirHomeMade
{
	struct FPiece
	{
		TArray<FVector> Points, Normals;
		TArray<FVector2D> Uv; // (a sheet's alone)
		TArray<FColor> Colours;
		TArray<int32> Triangles;
	};
	/** A stage's land, given before the painting begins, and that land as the field paints it (made with the painting); no
	 * stage, neither. */
	AirStageLand::Given StageGiven;
	std::unique_ptr<const AirStageLand::Near> StageLand;
	/** A stage's: whether the field can lie there. */
	bool bFits = true;
	/** A stage's: each picture's sheet, on the land's own triangles. */
	TArray<FPiece> Sheets;
	AirField::Site Site;
	std::string Model;
	std::vector<AirLand::Frame> Frames;
	TArray<CampaignTextures::FLevels> Levels;
	TArray<FPiece> Works;
	FPiece Wheels;
	std::vector<AirField::Stand> Fighters;
	int32 Faces = 0, Trees = 0, Houses = 0;
	double Asked = 0.0, Seconds = 0.0;

	bool OnStage() const { return StageGiven.Land != nullptr; }
	/** The ground the field lies on at a board point, metres. */
	double Ground(double X, double Y) const { return StageLand ? StageLand->Height(X, Y) : AirGround::BoardLand::LandHigh; }
	/** How far those that roll have come up or down with the ground, Into seconds into the shot, metres: one height for all
	 * of them, so that their wheels, one mesh, stay under them. */
	double Risen(double Into) const
	{
		double Sum = 0.0;
		int32 Rolling = 0;
		for (const AirField::Stand& F : Fighters)
		{
			if (F.bRolls && StageLand)
			{
				double X = 0.0, Y = 0.0, X0 = 0.0, Y0 = 0.0;
				AirField::ToBoard(Site, F.Ahead, F.Aside, X0, Y0);
				AirField::ToBoard(Site, F.Ahead - AirField::RollSpeed * Into, F.Aside, X, Y);
				Sum += Ground(X, Y) - Ground(X0, Y0);
				++Rolling;
			}
		}
		return Rolling > 0 ? Sum / Rolling : 0.0;
	}
};

namespace
{
	/** How far each of the three pictures lies over the battle's own ground, metres, the finest first. */
	constexpr double HomeLifts[3] = { 0.45, 0.30, 0.15 };
	/** Its fighters' keys, past the squadron's that takes off (AirDesk::Flyover::ClimbKey). */
	constexpr int32 HomeKey = AirDesk::Flyover::ClimbKey + 100;
	/** The sunlit gap: all of the sun within this of its middle, metres, and how far on it has faded into the shade. */
	constexpr double HomeSunWhole = 1300.0, HomeSunFade = 1500.0;

	FString HomeWide(const std::string& Text)
	{
		return FString(UTF8_TO_TCHAR(Text.c_str()));
	}

	/** A piece of the field in the engine's own arrays (AirField's x, y, z are the engine's, in metres). */
	FAirHomeMade::FPiece PieceOf(const AirField::Mesh& From, double Units)
	{
		FAirHomeMade::FPiece Out;
		const int32 N = static_cast<int32>(From.Count());
		Out.Points.Reserve(N);
		Out.Normals.Reserve(N);
		Out.Colours.Reserve(N);
		for (int32 K = 0; K < N; ++K)
		{
			const size_t At = static_cast<size_t>(K) * 3;
			Out.Points.Add(FVector(From.Points[At], From.Points[At + 1], From.Points[At + 2]) * Units);
			Out.Normals.Add(FVector(From.Normals[At], From.Normals[At + 1], From.Normals[At + 2]));
			Out.Colours.Add(FColor(From.Colours[At], From.Colours[At + 1], From.Colours[At + 2], 255));
		}
		Out.Triangles.Append(From.Triangles.data(), static_cast<int32>(From.Triangles.size()));
		return Out;
	}

	/** A stage's land under a picture as that picture's sheet, Lift metres over it (AAirBattle::World's axes: the board's
	 * north is the engine's X, its east the engine's Y). */
	FAirHomeMade::FPiece SheetOf(const AirStageLand::Sheet& From, const AirLand::Frame& F, double Lift, double Units)
	{
		FAirHomeMade::FPiece Out;
		const int32 N = static_cast<int32>(From.Count());
		Out.Points.Reserve(N);
		Out.Normals.Reserve(N);
		Out.Uv.Reserve(N);
		for (int32 K = 0; K < N; ++K)
		{
			const size_t At = static_cast<size_t>(K) * 3;
			const double X = From.Points[At], Y = From.Points[At + 1];
			Out.Points.Add(FVector(Y, X, From.Points[At + 2] + Lift) * Units);
			Out.Normals.Add(FVector(From.Normals[At + 1], From.Normals[At], From.Normals[At + 2]));
			Out.Uv.Add(FVector2D((X - F.X0) / (F.X1() - F.X0), (F.Y1() - Y) / (F.Y1() - F.Y0)));
		}
		Out.Colours.Init(FColor::White, N);
		Out.Triangles.Reserve(static_cast<int32>(From.Triangles.size()));
		for (size_t K = 0; K + 2 < From.Triangles.size(); K += 3)
		{
			const int32 A = From.Triangles[K], B = From.Triangles[K + 1], C = From.Triangles[K + 2];
			const FVector Facing = (Out.Points[B] - Out.Points[C]) ^ (Out.Points[A] - Out.Points[C]);
			Out.Triangles.Append(Facing.Z >= 0.0 ? TArray<int32>{ A, B, C } : TArray<int32>{ A, C, B });
		}
		return Out;
	}
}

void AAirBattle::HomeSun()
{
	AirDesk::Flyover::Field Home;
	if (!bDeckShade || !DeckShadeInk || !State.IsValid() || !State->bHomeField || !State->Fly.Home(Home))
	{
		return;
	}
	// (the deck's own shade, with a gap over the field and the way the shot looks along it)
	AirField::Site Site;
	Site.X = Home.At.X;
	Site.Y = Home.At.Y;
	Site.Heading = Home.Heading;
	double X = 0.0, Y = 0.0;
	AirField::ToBoard(Site, 650.0, -120.0, X, Y);
	const FVector Sun = TowardSun().GetSafeNormal();
	AirSky::DeckShade Shade = AirSky::ShadeOf(State->Sky);
	const AirSky::Vec Middle(X, Y, AirGround::BoardLand::LandHigh), Toward(Sun.Y, Sun.X, Sun.Z);
	AirSky::OpenTarget(Shade, State->Sky, Toward); // (kept: the picture is laid whole again)
	const double Was = Shade.At(Middle, Toward);
	AirSky::OpenOver(Shade, Middle, Toward, HomeSunWhole, HomeSunFade);
	UTexture2D* Sheet = DeckShadePicture(Shade);
	if (!Sheet)
	{
		return;
	}
	DeckShadeSheet = Sheet;
	DeckShadeInk->SetTextureParameterValue(TEXT("Shade"), Sheet);
	UE_LOG(LogTheater, Display, TEXT("Air battle: the take-off's field gets %.2f of the sun through a gap in the deck (%.2f without it)."), Shade.At(Middle, Toward), Was);
}

void AAirBattle::HomeAsk()
{
	const FAirBattleState& S = *State;
	AirDesk::Flyover::Field Home;
	if (!S.Fly.Home(Home))
	{
		return;
	}
	HomeMade = MakeShared<FAirHomeMade, ESPMode::ThreadSafe>();
	HomeMade->Site.X = Home.At.X;
	HomeMade->Site.Y = Home.At.Y;
	HomeMade->Site.Heading = Home.Heading;
	HomeMade->Site.EyeX = Home.Eye.X;
	HomeMade->Site.EyeY = Home.Eye.Y;
	HomeMade->Site.Look = std::atan2(Home.Look.X - Home.Eye.X, Home.Look.Y - Home.Eye.Y);
	HomeMade->Site.Nation = Home.Nation;
	HomeMade->Site.Span = Home.Span;
	HomeMade->Site.Seed = S.Recording.Seed ? S.Recording.Seed : 238;
	HomeMade->Model = Home.Model;
	HomeMade->Asked = FPlatformTime::Seconds();
	if (Stage && Stage->IsRaised())
	{
		AirStageLand::Given& Given = HomeMade->StageGiven;
		Given.Land = Stage->LandDrawn();
		Given.Stage = S.Board.StageKey;
		Given.AimX = S.Board.StageAimX;
		Given.AimY = S.Board.StageAimY;
		Given.Turn = S.Board.StageTurn;
		Given.TargetX = S.Board.TargetX;
		Given.TargetY = S.Board.TargetY;
		const FVector Sun = TowardSun().GetSafeNormal();
		Given.SunX = Sun.Y;
		Given.SunY = Sun.X;
		Given.SunZ = Sun.Z;
		Given.X = Home.At.X;
		Given.Y = Home.At.Y;
		Given.Seed = HomeMade->Site.Seed;
		// (the raid that opens the battle is the first this field ever sees, and the stages lie in the tropics)
		HomeMade->Site.bUntouched = true;
		HomeMade->Site.bPalms = true;
	}
	// (on the painters' own threads, as the battle's ground is painted: never in the way of the frame's own jobs. The
	// country's painter is only read: nothing it holds is changed by painting; nor is a stage's land)
	HomePainting = AirBands::Aside([Made = HomeMade, Land = LandMade, Units = UnitsPerMetre]()
	{
		const double Began = FPlatformTime::Seconds();
		const AirField::Site& Site = Made->Site;
		if (Made->OnStage())
		{
			Made->StageLand = std::make_unique<const AirStageLand::Near>(Made->StageGiven);
			Made->bFits = Made->StageLand->Carries(Site);
			if (!Made->bFits)
			{
				return;
			}
		}
		const AirLand::Country& Country = Made->OnStage() ? static_cast<const AirLand::Country&>(*Made->StageLand) : *Land->Painter;
		Made->Frames = AirField::Frames(Site);
		Made->Levels.SetNum(static_cast<int32>(Made->Frames.size()));
		Made->Sheets.SetNum(Made->OnStage() ? Made->Levels.Num() : 0);
		for (int32 K = 0; K < Made->Levels.Num(); ++K)
		{
			const AirLand::Frame& F = Made->Frames[static_cast<size_t>(K)];
			std::vector<uint8_t> Rgba(static_cast<size_t>(F.W) * F.H * 4);
			std::vector<float> Heights(static_cast<size_t>(F.W) * F.H);
			// (in small bands of rows, as the battle's own ground: Battle/AirBands.h)
			AirBands::Rows(F.H, AirBands::PaintEach, EParallelForFlags::BackgroundPriority, [&](int32 Row0, int32 Row1) { AirField::Paint(Site, Country, F, Row0, Row1, Rgba.data(), Heights.data()); });
			if (K == 1)
			{
				// (what stands there, off the middle picture before its shadows are laid)
				AirField::Made Built = AirField::Build(Site, Country, F, Rgba.data(), Heights.data());
				if (Made->OnStage())
				{
					AirStageLand::Drape(Built.Works, Site, *Made->StageLand);
					AirStageLand::Drape(Built.Wheels, Site, *Made->StageLand);
				}
				for (const AirField::Mesh& Piece : AirField::Cut(Built.Works, 30000))
				{
					Made->Works.Add(PieceOf(Piece, Units));
				}
				Made->Wheels = PieceOf(Built.Wheels, Units);
				Made->Fighters = Built.Fighters;
				Made->Faces = static_cast<int32>(Built.Works.Triangles.size() / 3);
				Made->Trees = Built.Trees;
				Made->Houses = Built.Houses;
			}
			if (AirLand::Painter::Shades(F))
			{
				AirBands::Rows(F.H, AirBands::ShadeEach, EParallelForFlags::BackgroundPriority, [&](int32 Row0, int32 Row1) { Country.ShadeRows(F, Row0, Row1, Rgba.data(), Heights.data()); });
			}
			TArray<FColor> Pixels;
			Pixels.SetNumUninitialized(F.W * F.H);
			for (int32 I = 0; I < Pixels.Num(); ++I)
			{
				const uint8_t* C = &Rgba[static_cast<size_t>(I) * 4];
				Pixels[I] = FColor(C[0], C[1], C[2], 255);
			}
			CampaignTextures::MakeLevels(F.W, F.H, Pixels, true, Made->Levels[K], true, AirBands::Spread());
			if (Made->Sheets.IsValidIndex(K))
			{
				Made->Sheets[K] = SheetOf(Made->StageLand->Under(F), F, HomeLifts[FMath::Min(K, 2)], Units);
			}
		}
		Made->Seconds = FPlatformTime::Seconds() - Began;
	});
}

bool AAirBattle::HomeLay(int32 Piece)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_HomeLay);
	// One piece of it, by its number: the three pictures' sheets, the works, the rolling wheels, then the aircraft of the
	// shot, those that take off first. All of it out of sight. False when there is no such piece: it is all laid.
	FAirHomeMade& Made = *HomeMade;
	const FAirBattleState& S = *State;
	auto Hang = [this](const FString& Name)
	{
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, MakeUniqueObjectName(this, UProceduralMeshComponent::StaticClass(), *Name));
		Mesh->SetupAttachment(Root);
		Mesh->bUseAsyncCooking = false;
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false); // (its shadows are painted on its ground)
		Mesh->SetVisibility(false);
		Mesh->RegisterComponent();
		HomeWorks.Add(Mesh);
		return Mesh;
	};
	const double Field = Made.Ground(Made.Site.X, Made.Site.Y) + HomeLifts[0];
	const FVector At = World(Made.Site.X, Made.Site.Y, Field);
	const FRotator Way(0.0, FMath::RadiansToDegrees(Made.Site.Heading), 0.0);
	auto Works = [&](const FString& Name, const FAirHomeMade::FPiece& Of)
	{
		UProceduralMeshComponent* Mesh = Hang(Name);
		Mesh->CreateMeshSection(0, Of.Points, Of.Triangles, Of.Normals, TArray<FVector2D>(), Of.Colours, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, PlainInk);
		Mesh->SetRelativeLocationAndRotation(At, Way);
		return Mesh;
	};
	if (Piece < Made.Levels.Num())
	{
		UMaterialInterface* Cloth = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Flag.M_Flag"));
		const AirLand::Frame& F = Made.Frames[static_cast<size_t>(Piece)];
		// (its name free where the picture is really kept, the transient package, and without a number of its own: the
		// engine drops that number. Asked of this battle, all three were called AirHomePicture_0, and each was made over
		// the one before while its sheet still wore it: the middle one was black on the Mac, 25 December 2026)
		UTexture2D* Picture = Cloth ? CampaignTextures::CreateFromLevels(Made.Levels[Piece], false, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("AirHomePicture")), false, true) : nullptr;
		if (!Picture)
		{
			return true;
		}
		HomePictures.Add(Picture);
		// (LayLand's ink: the cloth of a standard, its picture the ground, lit by the sun as the land is)
		UMaterialInstanceDynamic* Ink = UMaterialInstanceDynamic::Create(Cloth, this);
		Ink->SetTextureParameterValue(TEXT("Flag"), Picture);
		Ink->SetScalarParameterValue(TEXT("Glow"), 0.0f);
		Ink->SetScalarParameterValue(TEXT("Fade"), 0.0f);
		Ink->SetScalarParameterValue(TEXT("Drain"), 0.0f);
		Ink->SetScalarParameterValue(TEXT("Veiled"), 0.0f);
		Ink->SetScalarParameterValue(TEXT("Roughness"), 0.92f);
		HomeInks.Add(Ink);
		if (Made.Sheets.IsValidIndex(Piece))
		{
			// (a stage's: on the land's own triangles, made aside with the picture)
			const FAirHomeMade::FPiece& Sheet = Made.Sheets[Piece];
			UProceduralMeshComponent* Laid = Hang(FString::Printf(TEXT("AirHomeSheet_%d"), Piece));
			Laid->CreateMeshSection(0, Sheet.Points, Sheet.Triangles, Sheet.Normals, Sheet.Uv, Sheet.Colours, TArray<FProcMeshTangent>(), false);
			Laid->SetMaterial(0, Ink);
			Made.Sheets[Piece] = FAirHomeMade::FPiece();
			Made.Levels[Piece] = CampaignTextures::FLevels();
			return true;
		}
		// (cells of some 150 to 400 m, their corners at the ground's own height: a coast's step is kept)
		const AirGround::BoardLand Land(S.Board.Land);
		const int32 Cells = Piece == 0 ? 6 : 24;
		TArray<FVector> V, Normals;
		TArray<FVector2D> Uv;
		TArray<FColor> Colours;
		TArray<int32> T;
		for (int32 J = 0; J <= Cells; ++J)
		{
			for (int32 I = 0; I <= Cells; ++I)
			{
				const double X = F.X0 + (F.X1() - F.X0) * I / Cells, Y = F.Y0 + (F.Y1() - F.Y0) * J / Cells;
				const double High = Land.IsEmpty() ? AirGround::BoardLand::LandHigh : Land.At(X, Y);
				V.Add(World(X, Y, High + HomeLifts[FMath::Min(Piece, 2)]));
				Uv.Add(FVector2D((X - F.X0) / (F.X1() - F.X0), (F.Y1() - Y) / (F.Y1() - F.Y0)));
			}
		}
		auto Up = [&V, &T](int32 A, int32 B, int32 C)
		{
			const FVector Facing = (V[B] - V[C]) ^ (V[A] - V[C]);
			T.Append(Facing.Z >= 0.0 ? TArray<int32>{ A, B, C } : TArray<int32>{ A, C, B });
		};
		for (int32 J = 0; J < Cells; ++J)
		{
			for (int32 I = 0; I < Cells; ++I)
			{
				const int32 A = J * (Cells + 1) + I;
				Up(A, A + 1, A + Cells + 2);
				Up(A, A + Cells + 2, A + Cells + 1);
			}
		}
		Normals.Init(LandNormal(), V.Num()); // (lit as the country it lies on)
		Colours.Init(FColor::White, V.Num());
		UProceduralMeshComponent* Mesh = Hang(FString::Printf(TEXT("AirHomeSheet_%d"), Piece));
		Mesh->CreateMeshSection(0, V, T, Normals, Uv, Colours, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, Ink);
		Made.Levels[Piece] = CampaignTextures::FLevels(); // (the picture is the drawing thread's now)
		return true;
	}
	Piece -= Made.Levels.Num();
	if (Piece < Made.Works.Num())
	{
		Works(FString::Printf(TEXT("AirHomeWorks_%d"), Piece), Made.Works[Piece]);
		Made.Works[Piece] = FAirHomeMade::FPiece();
		return true;
	}
	Piece -= Made.Works.Num();
	if (Piece == 0)
	{
		HomeWheels = Works(TEXT("AirHomeWheels"), Made.Wheels);
		return true;
	}
	Piece -= 1;
	// (the aircraft made before the shot, one a frame: made all at once on its first frame, they held it. Draw hides
	// what it does not draw, so they stay out of sight till then)
	std::vector<AirShow::PlaneOut> Shot = S.Fly.Climbers(AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong);
	HomeFighters(0.0, Shot);
	if (Piece < static_cast<int32>(Shot.size()))
	{
		const AirShow::PlaneOut& P = Shot[static_cast<size_t>(Piece)];
		if (UProceduralMeshComponent* Mesh = PlaneMesh(P.Key, HomeWide(P.Model), HomeWide(P.Nation), P.bFighter, P.Span, false, HullTriangle(P)))
		{
			Mesh->SetVisibility(false);
		}
		return true;
	}
	return false;
}

void AAirBattle::HomeFighters(double Into, std::vector<AirShow::PlaneOut>& Out) const
{
	if (!HomeMade.IsValid())
	{
		return;
	}
	const FAirHomeMade& Made = *HomeMade;
	const double Risen = Made.Risen(Into);
	for (size_t K = 0; K < Made.Fighters.size(); ++K)
	{
		const AirField::Stand& F = Made.Fighters[K];
		AirShow::PlaneOut P;
		P.Key = HomeKey + static_cast<int32>(K);
		P.Group = -1;
		P.Side = 1;
		P.bFighter = true;
		P.Model = Made.Model;
		P.Nation = Made.Site.Nation;
		double X = 0.0, Y = 0.0;
		AirField::ToBoard(Made.Site, F.Ahead, F.Aside, X, Y);
		const double Under = Made.Ground(X, Y) + (F.bRolls ? Risen : 0.0);
		AirField::ToBoard(Made.Site, F.Ahead - (F.bRolls ? AirField::RollSpeed * Into : 0.0), F.Aside, X, Y);
		P.At = AirShow::Vec(X, Y, Under + HomeLifts[0] + F.Up);
		P.Heading = std::fmod(FMath::RadiansToDegrees(Made.Site.Heading) + F.Heading + 720.0, 360.0);
		P.Pitch = F.Pitch;
		P.Span = Made.Site.Span;
		P.Speed = F.bRolls ? AirField::RollSpeed : 0.0;
		P.bOnGround = true;
		if (!F.bRolls)
		{
			// (her engine still: its blades to be seen, no disc; no soot, so nothing burnt about it)
			P.DeadEngines = { 1 };
			P.bFeathered = true;
		}
		Out.push_back(P);
	}
}

void AAirBattle::HomeStep()
{
	if (bHomeDone || !State.IsValid())
	{
		return;
	}
	const FAirBattleState& S = *State;
	if (!S.bFlyTried)
	{
		return; // (no flyover begun yet)
	}
	const bool bGlides = S.bFlying && S.GlideT >= 0.0;
	const bool bSeen = S.bFlying && !bGlides && S.Fly.HomeSeen(S.FlyT);
	if (!S.bHomeField || !S.bFlying || !S.Fly.Scrambling() || (bGlides && !bHomeShown))
	{
		HomeGone();
		return;
	}
	const bool bStage = Stage && Stage->IsRaised(); // (its ground is laid as it is raised: nothing to wait for)
	if (!HomeMade.IsValid() && bStage && !Stage->LandDrawn())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the take-off has no field built: this stage has no land."));
		HomeGone();
		return;
	}
	if (!HomeMade.IsValid())
	{
		if (bSeen)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: the take-off has no field built: %s."),
				LandMade.IsValid() ? TEXT("the battle's own ground was not laid in time") : TEXT("this battle's ground is not painted"));
			HomeGone();
			return;
		}
		if (!bStage && (LandPainting.IsValid() || !LandMade.IsValid() || !LandMade->Painter || LandPictures.Num() == 0))
		{
			return; // (after the battle's own ground, never beside it)
		}
		HomeAsk();
	}
	const bool bPictures = !ShotFolder.IsEmpty(); // (a picture run waits for it, so that every picture has it)
	if (HomePainting.IsValid())
	{
		if (!bPictures && !HomePainting.IsReady())
		{
			if (bSeen)
			{
				UE_LOG(LogTheater, Display, TEXT("Air battle: the take-off's field was still being painted when the shot began, %.1f s after it was asked for, the shot having waited %.1f s: left out."),
					FPlatformTime::Seconds() - (HomeMade.IsValid() ? HomeMade->Asked : FPlatformTime::Seconds()), S.FlyWaited);
				HomeGone();
			}
			return;
		}
		HomePainting.Wait();
		HomePainting = TFuture<void>();
	}
	if (!HomeMade.IsValid())
	{
		HomeGone();
		return;
	}
	if (!HomeMade->bFits)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the take-off has no field built: the stage's land there is too steep for one, or too near the water."));
		HomeGone();
		return;
	}
	if (HomeLaid >= 0)
	{
		// (a piece a frame; what is left when the shot begins, at once)
		bool bMore = true;
		do
		{
			bMore = HomeLay(HomeLaid);
			HomeLaid = bMore ? HomeLaid + 1 : -1;
		}
		while (bMore && (bPictures || bSeen));
		if (!bMore)
		{
			const FAirHomeMade& Made = *HomeMade;
			UE_LOG(LogTheater, Display, TEXT("Air battle: the take-off's field, %s: %d faces in %d pieces, %d trees, %d houses, %d fighters on the ground; painted aside in %.2f s, laid %.2f s after it was asked for, %.1f s before its shot."),
				*HomeWide(Made.Site.Nation), Made.Faces, HomeWorks.Num(), Made.Trees, Made.Houses, static_cast<int32>(Made.Fighters.size()), Made.Seconds,
				FPlatformTime::Seconds() - Made.Asked, AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong - S.FlyT);
		}
	}
	if (bSeen && !bHomeShown)
	{
		bHomeShown = true;
		if (S.FlyWaited > 0.0)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: the take-off's shot waited %.2f s for its field."), S.FlyWaited);
		}
		for (UProceduralMeshComponent* Mesh : HomeWorks)
		{
			if (Mesh)
			{
				Mesh->SetVisibility(true);
			}
		}
		if (bStage)
		{
			Stage->ShowRunwayBy(HomeMade->Site.X, HomeMade->Site.Y, false); // (the stage's own bare strip lies there)
		}
	}
	if (bHomeShown && HomeWheels)
	{
		// (the wheels go with those that roll, back down the track)
		const double Rolled = AirField::RollSpeed * HomeInto();
		double X = 0.0, Y = 0.0;
		AirField::ToBoard(HomeMade->Site, -Rolled, 0.0, X, Y);
		HomeWheels->SetRelativeLocation(World(X, Y, HomeMade->Ground(HomeMade->Site.X, HomeMade->Site.Y) + HomeMade->Risen(HomeInto()) + HomeLifts[0]));
	}
}

double AAirBattle::HomeInto() const
{
	const FAirBattleState& S = *State;
	return FMath::Max(0.0, S.FlyT - AirDesk::Flyover::RaidLong - AirDesk::Flyover::TargetLong + FMath::Max(0.0, S.GlideT));
}

void AAirBattle::HomeDrawn(std::vector<AirShow::PlaneOut>& Out) const
{
	if (!bHomeShown || !State.IsValid())
	{
		return;
	}
	const FAirBattleState& S = *State;
	if (Out.empty())
	{
		// (the glide: the squadron climbs on while the eye leaves, or it would be gone on the glide's first frame)
		Out = S.Show.Planes();
		const std::vector<AirShow::PlaneOut> Climbers = S.Fly.Climbers(S.FlyT + FMath::Max(0.0, S.GlideT), S.GlideLong);
		Out.insert(Out.end(), Climbers.begin(), Climbers.end());
	}
	HomeFighters(HomeInto(), Out);
}

void AAirBattle::HomeGone()
{
	bHomeDone = true;
	if (bHomeShown && HomeMade.IsValid() && HomeMade->OnStage() && Stage)
	{
		Stage->ShowRunwayBy(HomeMade->Site.X, HomeMade->Site.Y, true);
	}
	bHomeShown = false;
	HomeLaid = -1;
	for (UProceduralMeshComponent* Mesh : HomeWorks)
	{
		if (Mesh)
		{
			Mesh->DestroyComponent();
		}
	}
	HomeWorks.Empty();
	HomeWheels = nullptr;
	HomeInks.Empty();
	HomePictures.Empty(); // (some 50 MB, let go at the next collection)
	HomeMade.Reset(); // (its fighters are no longer given to Draw, which hides them as it does the squadron's)
	HomePainting = TFuture<void>(); // (still painting, it finishes on what it holds and lets go)
}
