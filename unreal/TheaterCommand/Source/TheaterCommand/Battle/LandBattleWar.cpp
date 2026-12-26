// The war round a land battle, and the smoke that gathers over it (release 2; Brian, 25 December 2026: "i want the air
// battles to be grand and epic feeling", "do the same for land battles and sea battles", "make it realistic and cinimatic
// feeling"). Two trial words, each off until he has seen it:
//
//   farfront     what stands on the skyline beyond the field: smoke columns over burning places, leaning with the battle's
//                own wind; gun lines' flashes running along the horizon; a barrage that walks along a distant ridge.
//                Nothing of it is a unit, a gun or a man, and none of it lies on the field (Battle/LandFront).
//   battlesmoke  what this battle's own shells, guns and burning vehicles leave lying over the field: low banks of thin
//                smoke that go off with the wind, and a haze up to a third thicker while the fight lasts (Battle/LandPall).
//
// Both are cards that face the eye, all of a kind in one mesh and one draw in one paint, M_LandVeil; what each card is, is
// worked out by Battle/LandVeil, which the film maker in the cloud draws by too (Tools/land_film), so the clips he judges
// show these very cards. No shadow, no custom depth, no light of their own, no collision. "LandFarWar" is laid again some
// twenty times a second (its smoke climbs a few metres a second, kilometres off), "LandBanks" each frame there is one.
//
// And a third trial word, off until he has seen it too (26 December 2026: "make it more realistic, and dramatic battles"):
//
//   fieldfires   ripe corn and dry grass that catch fire round a burning vehicle or from a shell, and creep off with the
//                wind (Battle/LandGrassFire). The flames and their smoke are cards of LandVeil's in one mesh, "LandFieldFires",
//                hung as the first is lit and gone when the last is out; the ground they leave is a skin on the field's own
//                paint, a mesh a patch of 32 m, and nothing stands on it any more. It hurts nobody, and keeps away from men.
//
// "-TheaterLandWar=sight,size,smoke" tries other numbers: how far one sees (times the day's own, 1), how big the war round
// the field is (0 a skirmish to 1 two corps; under 0 the battle's own size), and how much smoke gathers (times, 1).

#include "Battle/LandBattle.h"

#include "Battle/LandBattleState.h"
#include "Battle/LandCarpet.h"
#include "Battle/LandGrassFire.h"
#include "Battle/LandScape.h"
#include "Battle/LandVeil.h"
#include "Campaign/TheaterSpeed.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TheaterCommand.h"

#include <algorithm>
#include <cmath>
#include <vector>

/** (a name of its own, as LandWarm has: the build may join this file to another) */
namespace LandWar
{
	/** How far one sees over the ground in the bocage's own summer air, metres, and that air's density as the haze has it
	 * (HideTheTable): any other day's air by the share of the two. The film maker's clips are painted in the same air. */
	constexpr double SightInAir = 3500.0, AirDensity = 0.0069;
	/** The skyline is laid again so often, real seconds: every third frame of sixty, every second of thirty. */
	constexpr double FarEvery = 0.045;
	/** The haze is told again once it has changed by this share. */
	constexpr double HazeStep = 0.01;
	/** So many units in the battle make the war round it as big as it gets. */
	constexpr double UnitsForAll = 16.0;
	/** A burning vehicle's smoke: a 105 mm shell's share a second of life, and for how long, seconds of life. */
	constexpr double WreckGives = 0.05, WreckLasts = 240.0;
	/** The smallest gun whose own smoke is told, mm, and its share of the shell's. */
	constexpr double GunFrom = 37.0, GunGives = 0.25;
	/** A burning field's smoke at each of its feet: a 105 mm shell's share a second of life, and how black. */
	constexpr double FieldGives = 0.02, FieldBlack = 0.25;
	/** Burning fields, real seconds: how often they are told where the men are, how often the grass squares that burnt off
	 * are laid again, how often a patch of black ground is, and how many rows of a new patch are asked for in a frame. */
	constexpr double MenEvery = 0.25, BaredEvery = 0.8, SkinEvery = 0.12;
	/** Their flames and smoke are laid again so often: every second frame of sixty, every frame of thirty. */
	constexpr double FlamesEvery = 0.028;
	constexpr int SkinRows = 4;

	/** One mesh's points as Unreal takes them, kept from frame to frame. */
	struct FLaid
	{
		std::vector<LandVeil::Point> Points;
		TArray<FVector> At;
		TArray<FVector2D> Spot, Shows, Light, Wear;
		TArray<FColor> Inks;
	};
}

struct FLandFieldsAfire
{
	LandWar::FLaid Laid;
	LandVeil::View View;
	std::vector<LandVeil::Card> Cards;
	std::vector<LandGrassFire::Spot> Men;
	std::vector<LandGrassFire::Fires::Foot> Smokes;
	/** The vehicles whose fire got into a field, or that burnt out on bare ground: nobody asks for them again. */
	std::vector<uint8_t> Asked;
	double LifeWas = 0.0, Clock = 0.0, KeptAt = -1.0, BaredAt = -1.0, SkinAt = -1.0, FlamesAt = -1.0;
	int Told = 0;
	bool bShown = false;
};

struct FLandWarRound
{
	bool bFar = false, bBanks = false;
	std::vector<LandFront::Piece> Front;
	LandPall::Pall Pall;
	LandWar::FLaid Far, Near;
	LandVeil::View View;
	double SmokeTimes = 1.0;
	double LifeWas = 0.0, FarAt = -1.0, Clock = 0.0;
	double HazeTold = 1.0;
	bool bBanksShown = false;
	/** The battle's haze as HideTheTable laid it: each one's density. */
	TArray<TPair<TWeakObjectPtr<UExponentialHeightFogComponent>, float>> Hazes;
};

namespace LandWar
{
	/** Whether a look is on trial (the ship list's gathered "-TheaterLandTrial="). */
	static bool Asked(const TCHAR* Word)
	{
		FString Trial;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterLandTrial="), Trial, false))
		{
			return false;
		}
		TArray<FString> Words;
		Trial.Replace(TEXT(" "), TEXT("")).ParseIntoArray(Words, TEXT(","), true);
		return Words.ContainsByPredicate([Word](const FString& One) { return One.Equals(Word, ESearchCase::IgnoreCase) || One.Equals(TEXT("all"), ESearchCase::IgnoreCase); });
	}

	/** The points turned into the world's own: the field's east and north are its Y and X. */
	static void Turn(FLaid& L, double UnitsPerMetre)
	{
		const int32 Many = static_cast<int32>(L.Points.size());
		L.At.SetNumUninitialized(Many, EAllowShrinking::No);
		L.Spot.SetNumUninitialized(Many, EAllowShrinking::No);
		L.Shows.SetNumUninitialized(Many, EAllowShrinking::No);
		L.Light.SetNumUninitialized(Many, EAllowShrinking::No);
		L.Wear.SetNumUninitialized(Many, EAllowShrinking::No);
		L.Inks.SetNumUninitialized(Many, EAllowShrinking::No);
		for (int32 K = 0; K < Many; ++K)
		{
			const LandVeil::Point& P = L.Points[static_cast<size_t>(K)];
			L.At[K] = FVector(P.Y * UnitsPerMetre, P.X * UnitsPerMetre, P.Z * UnitsPerMetre);
			L.Spot[K] = FVector2D(P.U, P.V);
			L.Shows[K] = FVector2D(P.Of, P.Picture);
			L.Light[K] = FVector2D(P.Side, P.Above);
			L.Wear[K] = FVector2D(P.Worn, P.Gain);
			L.Inks[K] = FColor(P.R, P.G, P.B, P.A);
		}
	}

	static UProceduralMeshComponent* Hang(AActor* Owner, USceneComponent* Under, const TCHAR* Name, int32 Order, UMaterialInterface* Ink, FLaid& L, double UnitsPerMetre)
	{
		Turn(L, UnitsPerMetre);
		TArray<int32> Triangles;
		Triangles.Reserve(L.At.Num() / 4 * 6);
		for (int32 K = 0; K + 3 < L.At.Num(); K += 4)
		{
			Triangles.Append({ K, K + 1, K + 2, K, K + 2, K + 3 });
		}
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Owner, MakeUniqueObjectName(Owner, UProceduralMeshComponent::StaticClass(), Name));
		Mesh->bUseAsyncCooking = false;
		Mesh->SetupAttachment(Under);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
		Mesh->SetTranslucentSortPriority(Order);
		Mesh->RegisterComponent();
		Mesh->CreateMeshSection(0, L.At, Triangles, TArray<FVector>(), L.Spot, L.Shows, L.Light, L.Wear, L.Inks, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, Ink);
		return Mesh;
	}

	static void Send(UProceduralMeshComponent* Mesh, FLaid& L, double UnitsPerMetre)
	{
		if (!Mesh)
		{
			return;
		}
		Turn(L, UnitsPerMetre);
		Mesh->UpdateMeshSection(0, L.At, TArray<FVector>(), L.Spot, L.Shows, L.Light, L.Wear, L.Inks, TArray<FProcMeshTangent>());
	}

	/** How far one sees in this battle's haze, metres (HazeLaid: its density at the field's ground). */
	static double SightIn(double HazeLaid, double Times)
	{
		return FMath::Clamp(SightInAir * AirDensity / FMath::Max(HazeLaid, 1e-5) * Times, 300.0, 20000.0);
	}

	static double GroundOf(const void* Of, double X, double Y)
	{
		return static_cast<const LandField::Ground*>(Of)->HeightAt(X, Y);
	}
}

void ALandBattle::MakeWar()
{
	// (a battle before this one on the same actor: what it left goes)
	for (TObjectPtr<UProceduralMeshComponent>* Old : { &FarWarMesh, &BanksMesh })
	{
		if (*Old)
		{
			(*Old)->DestroyComponent();
			*Old = nullptr;
		}
	}
	War.Reset();
	const bool bFar = LandWar::Asked(TEXT("farfront")), bBanks = LandWar::Asked(TEXT("battlesmoke"));
	if ((!bFar && !bBanks) || !State.IsValid() || !State->Field)
	{
		return;
	}
	const double Began = FPlatformTime::Seconds();
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_LandVeil.M_LandVeil"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Paint)
	{
		UE_LOG(LogTheater, Warning, TEXT("Land battle look: M_LandVeil is missing (run Tools/build_content.sh): no war on the skyline and no smoke lying over the field."));
		return;
	}
	FLandBattleState& S = *State;
	double SightTimes = 1.0, Size = -1.0, SmokeTimes = 1.0;
	FString Numbers;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterLandWar="), Numbers, false))
	{
		TArray<FString> Parts;
		Numbers.ParseIntoArray(Parts, TEXT(","), false);
		double* Into[] = { &SightTimes, &Size, &SmokeTimes };
		for (int32 K = 0; K < Parts.Num() && K < 3; ++K)
		{
			if (!Parts[K].TrimStartAndEnd().IsEmpty())
			{
				*Into[K] = FCString::Atod(*Parts[K]);
			}
		}
	}
	if (Size < 0.0)
	{
		Size = FMath::Clamp(static_cast<double>(S.Rec.Blocks.size()) / LandWar::UnitsForAll, 0.35, 1.0);
	}
	War = MakeShared<FLandWarRound>();
	FLandWarRound& W = *War;
	W.bFar = bFar;
	W.bBanks = bBanks;
	W.SmokeTimes = FMath::Clamp(SmokeTimes, 0.0, 5.0);
	W.LifeWas = S.Lived;
	// (the way to the sun in the field's own axes)
	W.View.SunX = TowardSun.Y;
	W.View.SunY = TowardSun.X;
	W.View.SunZ = TowardSun.Z;
	W.View.Sight = LandWar::SightIn(HazeLaid, SightTimes);
	const LandField::Ground* Lies = S.Field.get();
	const double WindX = S.Rec.Weather.bWind ? S.Rec.Weather.WindX : 2.6, WindY = S.Rec.Weather.bWind ? S.Rec.Weather.WindY : 1.2; // (as the effects kit's smoke drifts: MakeFall)
	W.View.X = 0.5 * S.Rec.Ground.W;
	W.View.Y = 0.5 * S.Rec.Ground.H;
	W.View.Z = Lies->HeightAt(W.View.X, W.View.Y) + 2.0;

	UMaterialInstanceDynamic* Ink = UMaterialInstanceDynamic::Create(Paint, this);
	Ink->SetVectorParameterValue(TEXT("Haze"), FallInk);
	if (bFar)
	{
		LandFront::Settings F;
		F.Wide = S.Rec.Ground.W;
		F.Deep = S.Rec.Ground.H;
		F.WindX = WindX;
		F.WindY = WindY;
		F.SunX = W.View.SunX;
		F.SunY = W.View.SunY;
		F.SunZ = W.View.SunZ;
		F.Size = Size;
		// (fires and flashes light the haze as the sun goes: none of it from 7 degrees up, all from 10 under)
		F.Dark = FMath::Clamp((0.12 - W.View.SunZ) / 0.30, 0.0, 1.0);
		F.Wet = S.Weather.Kind == WeatherFall::Kind::None ? 0.0 : FMath::Clamp(S.Weather.Strength, 0.0, 1.0);
		F.Dust = LandScape::LookOf(Lies->LookWord()) == LandScape::Look::Desert ? 1.0 : 0.3;
		F.Seed = static_cast<uint32_t>(S.Rec.Seed);
		F.Ground = [Lies](double X, double Y) { return Lies->HeightAt(X, Y); };
		W.Front = LandFront::Make(F);
		LandVeil::LayFront(W.Front, S.Lived, W.View, W.Far.Points);
		FarWarMesh = LandWar::Hang(this, Root, TEXT("LandFarWar"), -15, Ink, W.Far, UnitsPerMetre); // (over the film sky's dome and the puffs of the sky, -20; under all that is on the field)
	}
	if (bBanks)
	{
		W.Pall.Begin(WindX, WindY, static_cast<uint32_t>(S.Rec.Seed));
		LandVeil::LayPall(W.Pall, &LandWar::GroundOf, Lies, W.View, W.Near.Points);
		BanksMesh = LandWar::Hang(this, Root, TEXT("LandBanks"), -1, Ink, W.Near, UnitsPerMetre); // (behind the effects kit's own smoke, fire and dust)
		for (const FKeptHaze& Kept : KeptHazes)
		{
			if (UExponentialHeightFogComponent* Fog = Kept.Haze.Get())
			{
				W.Hazes.Emplace(Fog, Fog->FogDensity);
			}
		}
	}
	UE_LOG(LogTheater, Display, TEXT("Land battle look: the war beyond the field (\"farfront\") %s, %d pieces, its size %.2f; the smoke over the fight (\"battlesmoke\") %s; one sees %.0f m; in %.1f ms."), bFar ? TEXT("laid") : TEXT("off"),
		static_cast<int32>(W.Front.size()), Size, bBanks ? TEXT("on") : TEXT("off"), W.View.Sight, (FPlatformTime::Seconds() - Began) * 1000.0);
}

void ALandBattle::DrawWar(const FVector& EyeWorld, float RealSeconds)
{
	if (!War.IsValid() || !State.IsValid() || !State->Field)
	{
		return;
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(Land_War);
	THEATER_SPEED_SCOPE(LandWar);
	FLandBattleState& S = *State;
	FLandWarRound& W = *War;
	W.Clock += RealSeconds;
	W.View.X = EyeWorld.Y / UnitsPerMetre;
	W.View.Y = EyeWorld.X / UnitsPerMetre;
	W.View.Z = EyeWorld.Z / UnitsPerMetre;
	W.View.Lens = S.Pose.Fov;
	// (on the seconds of life the effects kit's own smoke runs on: it hangs still while the battle is held)
	const double Step = FMath::Clamp(S.Lived - W.LifeWas, 0.0, 10.0);
	W.LifeWas = S.Lived;
	if (W.bFar && (S.Pose.bCut || S.bEyeSwitched || W.FarAt < 0.0 || W.Clock - W.FarAt >= LandWar::FarEvery))
	{
		W.FarAt = W.Clock;
		LandVeil::LayFront(W.Front, S.Lived, W.View, W.Far.Points);
		LandWar::Send(FarWarMesh, W.Far, UnitsPerMetre);
	}
	if (!W.bBanks)
	{
		return;
	}
	// What this frame's fire leaves behind: every shell where it burst, every gun where it stands, every vehicle that burns.
	for (const LandPlay::Effect& E : S.Fx)
	{
		if (E.Kind == LandPlay::FxKind::Shell || E.Kind == LandPlay::FxKind::Size)
		{
			W.Pall.Add(E.At.X, E.At.Y, W.SmokeTimes * LandPall::Pall::MuchOf(E.CalibreMm > 0.0 ? E.CalibreMm : 75.0), 0.0);
		}
		else if (E.Kind == LandPlay::FxKind::Muzzle && E.CalibreMm >= LandWar::GunFrom)
		{
			W.Pall.Add(E.At.X, E.At.Y, W.SmokeTimes * LandWar::GunGives * LandPall::Pall::MuchOf(E.CalibreMm), 0.0);
		}
	}
	if (Step > 0.0 && S.Armour)
	{
		for (const LandKit::Vehicle& V : S.Armour->Vehicles())
		{
			if (V.BurnFrom >= 0.0 && S.Battle >= V.BurnFrom && (S.Battle - V.BurnFrom) * S.Life < LandWar::WreckLasts)
			{
				W.Pall.Add(V.Root.At.X, V.Root.At.Y, W.SmokeTimes * LandWar::WreckGives * Step, 1.0);
			}
		}
	}
	if (Step > 0.0)
	{
		W.Pall.Step(Step);
	}
	const bool bAny = W.Pall.Total() > 0.0;
	if (bAny || W.bBanksShown)
	{
		LandVeil::LayPall(W.Pall, &LandWar::GroundOf, S.Field.get(), W.View, W.Near.Points);
		LandWar::Send(BanksMesh, W.Near, UnitsPerMetre);
	}
	W.bBanksShown = bAny;
	const double Haze = W.Pall.Haze();
	if (FMath::Abs(Haze - W.HazeTold) >= LandWar::HazeStep)
	{
		W.HazeTold = Haze;
		for (const TPair<TWeakObjectPtr<UExponentialHeightFogComponent>, float>& Laid : W.Hazes)
		{
			if (UExponentialHeightFogComponent* Fog = Laid.Key.Get())
			{
				Fog->SetFogDensity(static_cast<float>(Laid.Value * Haze));
			}
		}
	}
}

void ALandBattle::MakeFields()
{
	// (a battle before this one on the same actor: what it left goes)
	if (FieldFiresMesh)
	{
		FieldFiresMesh->DestroyComponent();
		FieldFiresMesh = nullptr;
	}
	for (TObjectPtr<UProceduralMeshComponent>& Old : BurntMeshes)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	BurntMeshes.Reset();
	FieldsAfire.Reset();
	if (!State.IsValid() || !State->Field)
	{
		return;
	}
	FLandBattleState& S = *State;
	S.Fires.reset();
	if (!LandWar::Asked(TEXT("fieldfires")))
	{
		return;
	}
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_LandVeil.M_LandVeil"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Paint)
	{
		UE_LOG(LogTheater, Warning, TEXT("Land battle look: M_LandVeil is missing (run Tools/build_content.sh): no field burns."));
		return;
	}
	const LandField::Ground* Lies = S.Field.get();
	const LandCrater::Field* Holes = &S.Holes;
	LandGrassFire::Settings F;
	F.Wide = S.Rec.Ground.W;
	F.Deep = S.Rec.Ground.H;
	F.WindX = S.Rec.Weather.bWind ? S.Rec.Weather.WindX : 2.6; // (as the effects kit's smoke drifts)
	F.WindY = S.Rec.Weather.bWind ? S.Rec.Weather.WindY : 1.2;
	F.Seed = static_cast<uint32_t>(S.Rec.Seed);
	F.Grows = LandGrassFire::GrowsOn(*Lies, S.Weather.Kind != WeatherFall::Kind::None);
	F.Ground = [Lies](double X, double Y) { return Lies->DrawnZ(X, Y); };
	F.Top = [Lies, Holes](double X, double Y)
	{
		// (over the soil that older holes threw out: under it, it would show as a ring of unburnt straw)
		const double On = Lies->DrawnZ(X, Y);
		double Z = 0.0;
		return !Holes->InCut(X, Y) && Holes->TopAt(X, Y, Z) ? FMath::Max(Z, On) : On;
	};
	F.Shown = [Lies](double X, double Y) { return Lies->ShownAt(X, Y); };
	F.Dug = [Holes](double X, double Y) { return Holes->InCut(X, Y); };
	S.Fires = std::make_unique<LandGrassFire::Fires>();
	S.Fires->Begin(F);
	S.Fires->Ready();
	FieldsAfire = MakeShared<FLandFieldsAfire>();
	FLandFieldsAfire& A = *FieldsAfire;
	A.LifeWas = S.Lived;
	A.View.SunX = TowardSun.Y;
	A.View.SunY = TowardSun.X;
	A.View.SunZ = TowardSun.Z;
	A.View.Sight = LandWar::SightIn(HazeLaid, 1.0);
	UMaterialInstanceDynamic* Ink = UMaterialInstanceDynamic::Create(Paint, this);
	Ink->SetVectorParameterValue(TEXT("Haze"), FallInk);
	// (the mesh hung now, with nothing in it, and hidden: no hitch at the moment the first field catches)
	LandVeil::LayCards(A.Cards, LandGrassFire::Fires::MostCards, A.View, A.Laid.Points);
	FieldFiresMesh = LandWar::Hang(this, Root, TEXT("LandFieldFires"), 0, Ink, A.Laid, UnitsPerMetre); // (in front of the banks; among the effects kit's own)
	FieldFiresMesh->SetVisibility(false);
	UE_LOG(LogTheater, Display, TEXT("Land battle look: ripe corn and dry grass can catch fire (\"fieldfires\"): %d fires at the most, %d of them from shells."), LandGrassFire::Fires::MostFires, LandGrassFire::Fires::FromShells);
}

void ALandBattle::DrawFields(const FVector& EyeWorld, float RealSeconds)
{
	if (!FieldsAfire.IsValid() || !State.IsValid() || !State->Fires || !State->Field)
	{
		return;
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(Land_Fields);
	THEATER_SPEED_SCOPE(LandFields);
	FLandBattleState& S = *State;
	FLandFieldsAfire& A = *FieldsAfire;
	LandGrassFire::Fires& Fires = *S.Fires;
	A.Clock += RealSeconds;
	const double Step = FMath::Clamp(S.Lived - A.LifeWas, 0.0, 10.0);
	A.LifeWas = S.Lived;
	// Where everybody is: only while something burns or is about to, for no field burns where a man lies.
	const bool bRoom = Fires.Lit() < LandGrassFire::Fires::MostFires;
	const bool bKeep = S.Men && A.Clock >= A.KeptAt + LandWar::MenEvery;
	auto KeepMen = [&]()
	{
		A.KeptAt = A.Clock;
		A.Men.clear();
		for (int Man = 0; Man < S.Men->Count(); ++Man)
		{
			if (S.Men->Visible(Man))
			{
				const LandMen::Xform& At = S.Men->WorldFrame(Man);
				A.Men.push_back({ static_cast<double>(At.T[0]), static_cast<double>(At.T[1]) });
			}
		}
		Fires.Keep(A.Men);
	};
	bool bKept = false;
	if (bKeep && Fires.Alive())
	{
		KeepMen();
		bKept = true;
	}
	if (bRoom && Step > 0.0)
	{
		// A shell that falls in dry corn, one in many; a phosphorus round or a burning bomb, one in a few.
		for (const LandPlay::Effect& E : S.Fx)
		{
			const bool bShell = E.Kind == LandPlay::FxKind::Shell || E.Kind == LandPlay::FxKind::Size;
			const bool bBurning = E.Kind == LandPlay::FxKind::Screen && (E.Name == "wp" || E.Name == "canister");
			if ((bShell && !E.bArmour) || bBurning)
			{
				Fires.FromShell(E.At.X, E.At.Y, E.CalibreMm, bBurning);
			}
		}
		if (S.Armour)
		{
			const std::vector<LandKit::Vehicle>& All = S.Armour->Vehicles();
			A.Asked.resize(All.size(), 0);
			for (size_t K = 0; K < All.size(); ++K)
			{
				const LandKit::Vehicle& V = All[K];
				if (A.Asked[K] || V.BurnFrom < 0.0 || S.Battle < V.BurnFrom + LandGrassFire::Fires::WreckAfter(static_cast<int>(K)))
				{
					continue;
				}
				if (!bKept && S.Men)
				{
					if (!bKeep)
					{
						break; // (asked again when the men's places are told: a quarter second at the most)
					}
					KeepMen();
					bKept = true;
				}
				A.Asked[K] = Fires.FromWreck(V.Root.At.X, V.Root.At.Y, V.Look().Long) || S.Battle > V.BurnFrom + LandGrassFire::Fires::WreckTries;
			}
		}
	}
	if (Step > 0.0)
	{
		Fires.Step(Step);
	}
	for (; A.Told < Fires.Lit(); ++A.Told)
	{
		UE_LOG(LogTheater, Display, TEXT("Land battle look: a field has caught fire at %.0f, %.0f (%.1f s of the battle; %d so far)"), Fires.LitAt(A.Told).X, Fires.LitAt(A.Told).Y, S.Battle, A.Told + 1);
	}
	if (Fires.Lit() == 0)
	{
		return;
	}
	// The grass and corn that burnt off, taken from what stands round the eye.
	if (Carpet.IsValid() && A.Clock >= A.BaredAt + LandWar::BaredEvery)
	{
		A.BaredAt = A.Clock;
		for (const LandGrassFire::Spot& At : Fires.TakeBared())
		{
			Carpet->Mark(At.X, At.Y, 0.71 * LandGrassFire::Fires::BaredSide);
		}
	}
	// The black ground, a patch at a time.
	const bool bSkin = A.Clock >= A.SkinAt + LandWar::SkinEvery;
	for (const int Patch : Fires.TakeChanged(bSkin ? 1 : 0, LandWar::SkinRows))
	{
		A.SkinAt = A.Clock;
		SendBurnt(Patch);
	}
	// The flames and their smoke.
	const bool bAny = Fires.Alive();
	if (bAny && (S.Pose.bCut || S.bEyeSwitched || !A.bShown || A.Clock >= A.FlamesAt + LandWar::FlamesEvery))
	{
		A.FlamesAt = A.Clock;
		A.View.X = EyeWorld.Y / UnitsPerMetre;
		A.View.Y = EyeWorld.X / UnitsPerMetre;
		A.View.Z = EyeWorld.Z / UnitsPerMetre;
		A.View.Lens = S.Pose.Fov;
		Fires.Cards(A.View, A.Cards);
		LandVeil::LayCards(A.Cards, LandGrassFire::Fires::MostCards, A.View, A.Laid.Points);
		LandWar::Send(FieldFiresMesh, A.Laid, UnitsPerMetre);
	}
	// (and what they give to the smoke over the fight, "battlesmoke")
	if (bAny && Step > 0.0 && War.IsValid() && War->bBanks)
	{
		Fires.Smokes(A.Smokes);
		for (const LandGrassFire::Fires::Foot& At : A.Smokes)
		{
			War->Pall.Add(At.X, At.Y, War->SmokeTimes * LandWar::FieldGives * At.Strong * Step, LandWar::FieldBlack);
		}
	}
	if (bAny != A.bShown && FieldFiresMesh)
	{
		A.bShown = bAny;
		FieldFiresMesh->SetVisibility(bAny);
	}
}
