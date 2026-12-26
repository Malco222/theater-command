#include "Campaign/CampaignRaids.h"

#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignSounds.h"
#include "Campaign/MapRaidNight.h"
#include "Campaign/MapSeats.h"
#include "Campaign/TheaterSpeed.h"
#include "Campaign/TheaterStillMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TheaterCommand.h"

/*
 * (Release 2, tc.Map.TrueRaid.) A raid over the campaign map as a war film shows it. MapRaid.h says where every machine and
 * every bomb is at every moment, without Unreal; this flies the game's own models by it and draws the bombs' work with the
 * map's own smoke and fire. What it leaves alone: which raids are flown, by whom and with what loss (the rules), how long a
 * raid lasts (eleven seconds), its pencilled course, the report that opens when it is home, and the seam of the world.
 *
 * A raid is up to four groups. The first flies nine bombers with their fighters round them, the others three each, behind it
 * and higher. With the switch off, or without the sheet of billows (tc.Map.TrueSmoke), nothing here does anything and the raid
 * is the three great bombers it was.
 */

namespace
{
	namespace RaidShape = TheaterMapRaid;

	TAutoConsoleVariable<int32> CVarTrueRaid(
		TEXT("tc.Map.TrueRaid"), 0,
		TEXT("1: a raid over the campaign map is flown by a formation, each bomber on its own; its bombs are seen to fall and burst, and a bomber that is lost burns and goes down. 0: three great bombers as one piece. Read when a raid sets out; also -TheaterTrueRaid, -TheaterTrueRaid=0."));

	/** The size of a real metre of a bomber on the table: the greater machines a little smaller for their size, that a small one is still seen. */
	constexpr double BomberMetre = 0.21, FighterMetre = 0.235;
	constexpr double FighterWings = 4.0; // (map units: the room a fighter takes in a formation of its own)

	/**
	 * The coat of a machine high over the table: what stands between it and the eye gives back the sky, so it is paler
	 * and a little greyer than the same machine on the ground. In its own paint an olive bomber was lost on green land.
	 * (Air: how much of the sky there is of it. By night more, or she is a black shape on a black town.)
	 */
	FColor HighCoat(const FColor& Coat, float Air)
	{
		const FLinearColor Paint(Coat);
		const float Grey = 0.30f * Paint.R + 0.59f * Paint.G + 0.11f * Paint.B;
		const float Greyed = 0.45f * Air, Lit = 1.0f + 1.2f * Air, Hazed = 0.15f * Air;
		FLinearColor Seen(FMath::Lerp(Paint.R, Grey, Greyed) * Lit + 0.80f * Hazed, FMath::Lerp(Paint.G, Grey, Greyed) * Lit + 0.92f * Hazed, FMath::Lerp(Paint.B, Grey, Greyed) * Lit + 1.06f * Hazed);
		FColor Out = Seen.GetClamped().ToFColor(true);
		Out.A = Coat.A;
		return Out;
	}
}

bool ACampaignMapActor::TrueRaidAsked()
{
	static const int32 Said = []
	{
		int32 Word = -1;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterTrueRaid="), Word) && FParse::Param(FCommandLine::Get(), TEXT("TheaterTrueRaid")))
		{
			Word = 1;
		}
		return Word;
	}();
	return Said >= 0 ? Said != 0 : CVarTrueRaid.GetValueOnGameThread() != 0;
}

bool ACampaignMapActor::MeetersField(const FSortie& Sortie, const FVector2D& Aimed, FVector2D& OutField, int32* OutRegion) const
{
	if (OutRegion)
	{
		*OutRegion = INDEX_NONE;
	}
	int32 From = Data.Regions.IsValidIndex(Sortie.MeetFrom) ? Sortie.MeetFrom : INDEX_NONE;
	if (From == INDEX_NONE && !Data.Regions.IsValidIndex(Sortie.Region))
	{
		return false;
	}
	if (From == INDEX_NONE && !AirfieldSpots.Contains(Sortie.Region))
	{
		// (no farther than a fighter would come from in the time the raid gives it: a short hop on the map)
		double Best = FMath::Square(150.0);
		for (const TPair<int32, FVector2D>& Field : AirfieldSpots)
		{
			const double Off = FVector2D::DistSquared(FVector2D(OverSeam() ? NearX(Field.Value.X, Aimed.X) : Field.Value.X, Field.Value.Y), Aimed);
			if (Off < Best && (!CampHolders.IsValidIndex(Field.Key) || CampHolders[Field.Key] == Sortie.Meet))
			{
				Best = Off;
				From = Field.Key;
			}
		}
	}
	// (AirfieldSpot of a town that has none: the open ground beside it where one would be laid)
	const int32 Which = From == INDEX_NONE ? Sortie.Region : From;
	OutField = AirfieldSpot(Which);
	if (OutRegion && AirfieldSpots.Contains(Which))
	{
		*OutRegion = Which;
	}
	OutField.X = OverSeam() ? NearX(OutField.X, Aimed.X) : OutField.X;
	return true;
}

void ACampaignMapActor::BeginTrueRaid(FFlight& Flight)
{
	const FSortie& Sortie = Flight.Sortie;
	const double U = UnitScale;
	FVector2D FieldOn, AimedOn;
	RaidEnds(Sortie, FieldOn, AimedOn);
	const FVector Field0 = SurfacePoint(FieldOn.X, FieldOn.Y, 0.3), Aim = SurfacePoint(AimedOn.X, AimedOn.Y, 0.3);
	TSharedPtr<FTrueRaid> Made = MakeShared<FTrueRaid>();
	FTrueRaid& Raid = *Made;
	Raid.bBombers = Sortie.bBombers;
	Raid.bNight = Sortie.bNight && Sortie.bBombers;
	Raid.Leg = FVector::Dist2D(Field0, Aim);
	// (how many groups of the same raid are in the air already)
	int32 Before = 0;
	for (const FFlight& Other : Flights)
	{
		Before += &Other != &Flight && Other.True.IsValid() && Other.Sortie.Region == Sortie.Region && Other.Sortie.To.Equals(Sortie.To, 0.5) && Flight.Began - Other.Began < 3.0 ? 1 : 0;
	}
	Raid.bLeads = Before == 0;
	// (what may burn of it: no more than a dozen fires are lit by raids at one time, and every raid lights something)
	Raid.Fires = 12;
	for (const FRaidHit& Kept : RaidHits) { Raid.Fires -= Kept.bFire && Flight.Began - Kept.When < 20.0 ? 1 : 0; }
	for (const FFlight& Other : Flights) { Raid.Fires -= &Other != &Flight && Other.True.IsValid() ? Other.True->Fires : 0; }
	Raid.Fires = FMath::Clamp(Raid.Fires, 2, 8);
	Raid.Seed = static_cast<uint32>(FMath::Max(Sortie.Region, 0) * 211 + FMath::Max(Sortie.From, 0) * 37 + Before * 13 + 7 + (RaidsFlown++) * 5003);

	Raid.Bomber.Name = Sortie.bBombers ? FMiniatureMesh::MainBomberOf(Sortie.Nation) : FMiniatureMesh::MainFighterOf(Sortie.Nation);
	Raid.Guard.Name = FMiniatureMesh::MainFighterOf(Sortie.Nation);
	Raid.Rival.Name = Sortie.Meet.IsEmpty() ? FString() : FMiniatureMesh::MainFighterOf(Sortie.Meet);
	Raid.Guard.Metre = Raid.Rival.Metre = FighterMetre * U;
	double Span = 11.0;
	{
		// (the model is read once, a unit to the metre, to learn its wings; its size on the table comes with its place)
		Raid.Bomber.Model.Vehicle(Raid.Bomber.Name, FVector::ZeroVector, 1.0, 0.0, false);
		double Least = 0.0, Most = 0.0;
		for (const FVector& Point : Raid.Bomber.Model.Vertices)
		{
			Least = FMath::Min(Least, Point.Y);
			Most = FMath::Max(Most, Point.Y);
		}
		if (Most - Least > 4.0)
		{
			Span = Most - Least;
		}
	}
	Raid.Bomber.Metre = Sortie.bBombers ? BomberMetre * FMath::Pow(22.6 / Span, 0.45) * U : FighterMetre * U;
	Raid.Wings = Raid.Bomber.Metre * Span;

	RaidShape::FAsk Ask;
	Ask.Leg = Raid.Leg / U;
	Ask.Wings = Sortie.bBombers ? Raid.Wings / U : FighterWings;
	Ask.Town = Data.Regions.IsValidIndex(Sortie.Region) ? TownRadius(Sortie.Region) : 5.0;
	Ask.Planes = !Sortie.bBombers ? 6 : Before == 0 ? RaidShape::MostPlanes : 3;
	Ask.bNight = Raid.bNight;
	Ask.bBombs = Sortie.bBombers;
	Ask.Loss = Sortie.bBombers ? static_cast<double>(Sortie.Loss) : 0.0;
	Ask.Seed = Raid.Seed;
	Ask.Late = Before > 0 ? 1.9 + 1.5 * Before : 0.0; // (behind the last of the nine)
	Ask.Above = 0.55 * Before;
	Raid.Guards = Sortie.bBombers && Sortie.bEscort && !Raid.bNight ? (Before == 0 ? RaidShape::Guards : 2) : 0;
	Raid.Rivals = Raid.Rival.Name.IsEmpty() ? 0 : Before == 0 ? RaidShape::Rivals : 2;
	Raid.Field = Field0;
	Raid.Course = (Aim - Field0).GetSafeNormal2D();
	if (Raid.Course.IsNearlyZero())
	{
		Raid.Course = FVector::ForwardVector;
	}
	Raid.Abeam = FVector(-Raid.Course.Y, Raid.Course.X, 0.0);
	// The fighters that meet them take off along the runway of an airfield and land along it again. Over the open sea they come from
	// far off, and so do those that meet the groups behind the first, or a second raid while a field's own fighters are up.
	Ask.Rise = RaidShape::FSpot{ Ask.Leg, 0.0, 1.0 };
	FVector2D Theirs;
	int32 Whose = INDEX_NONE;
	bool bFree = Before == 0 && Raid.Rivals > 0 && MeetersField(Sortie, AimedOn, Theirs, &Whose);
	for (const FFlight& Other : Flights)
	{
		bFree &= &Other == &Flight || !Other.True.IsValid() || Other.True->Rivals == 0 || !Other.True->Plan.bField || (Whose == INDEX_NONE ? Other.Sortie.Region != Sortie.Region : Other.True->MeetField != Whose);
	}
	if (bFree)
	{
		const FVector Off = SurfacePoint(Theirs.X, Theirs.Y, 0.3) - Field0;
		const FVector2D* const Lie = Whose != INDEX_NONE ? AirfieldLie.Find(Whose) : nullptr;
		Ask.Rise = RaidShape::FSpot{ FVector::DotProduct(Off, Raid.Course) / U, FVector::DotProduct(Off, Raid.Abeam) / U, 0.3 };
		Ask.bField = true;
		double Lies = FMath::Atan2(Raid.Course.Y, Raid.Course.X), Metre = 0.5 * TheaterMapSeats::FieldUnit / 9.0;
		if (Lie)
		{
			// (its first runway, as BuildWorks or LayAirfield lays it, and its aircraft no larger than those that stand beside it)
			const FFieldRow Row = FieldRowOf(Whose);
			const FVector2D* const Level = AirfieldLevels.Find(Whose);
			const double Share = Level ? Level->Y : 1.0, Unit = TheaterMapSeats::FieldUnit * Row.Scale;
			Raid.MeetField = Whose;
			Metre *= Row.Scale;
			Lies = FMath::DegreesToRadians(Lie->X);
			Ask.RunLong = (2.9 + 0.45 * Lie->Y - 0.3) * TheaterMapSeats::FieldUnit * Share;
			Raid.Wheels = Row.At.Z + ((Level ? 0.132 : 0.1) * Unit + 1.2 * Metre) * U;
		}
		Ask.RunYaw = Lies - FMath::Atan2(Raid.Course.Y, Raid.Course.X);
		Ask.Parked = Metre / FighterMetre;
		ClearLanded(Whose, false);
	}
	Raid.Plan = RaidShape::Plan(Ask);
	Flight.True = Made;
	static bool bSaid = false;
	if (!bSaid)
	{
		bSaid = true;
		UE_LOG(LogTheater, Display, TEXT("True raid: %s, %d machines %.1f units across, %d fighters with them, %d against them, the way %.0f units, the first bomb strikes at %.1f s"),
			*Raid.Bomber.Name, Raid.Plan.Planes, Raid.Wings / U, Raid.Guards, Raid.Rivals, Ask.Leg, Raid.Plan.FirstLands * RaidShape::Lasts);
	}
}

void ACampaignMapActor::ClearLanded(int32 Field, bool bAll)
{
	const double Sees = SortieSeenFrom * 1.2 + 60.0 * UnitScale;
	for (int32 K = RaidLanded.Num() - 1; K >= 0; --K)
	{
		FRaidLanded& Each = RaidLanded[K];
		const FVector2D Looks = WorldToMap(LastAskedFocus), Stands(OverSeam() ? NearX(Each.Spot.X, Looks.X) : Each.Spot.X, Each.Spot.Y);
		const FVector2D* const Lies = AirfieldSpots.Find(Each.Field);
		if (!Each.Mesh || bAll || (Field != INDEX_NONE && Each.Field == Field) || (Each.Field != INDEX_NONE && (!Lies || !Lies->Equals(Each.FieldSpot, 0.01))) || FVector2D::Distance(Stands, Looks) * UnitScale > Sees)
		{
			if (Each.Mesh)
			{
				Each.Mesh->DestroyComponent();
			}
			RaidLanded.RemoveAtSwap(K, EAllowShrinking::No);
		}
	}
}

void ACampaignMapActor::EndTrueRaid(FFlight& Flight)
{
	if (!Flight.True.IsValid())
	{
		return;
	}
	FTrueRaid& Raid = *Flight.True;
	auto Gone = [](TObjectPtr<UProceduralMeshComponent>& Mesh)
	{
		if (Mesh)
		{
			Mesh->DestroyComponent();
			Mesh = nullptr;
		}
	};
	for (FTrueRaid::FMachine& Machine : Raid.Bombers) { Gone(Machine.Mesh); }
	for (FTrueRaid::FMachine& Machine : Raid.GuardAt) { Gone(Machine.Mesh); }
	for (FTrueRaid::FMachine& Machine : Raid.RivalAt)
	{
		// (those that have landed stay where they stand: aircraft do not go out like lamps)
		if (Machine.Mesh && Machine.bShown && Raid.Plan.bField && Machine.Aloft < 1.0e-6 && RaidLanded.Num() < 12)
		{
			FRaidLanded& Landed = RaidLanded.AddDefaulted_GetRef();
			Landed.Mesh = Machine.Mesh;
			Landed.Spot = WorldToMap(Machine.At);
			Landed.Field = Raid.MeetField;
			Landed.FieldSpot = Raid.MeetField != INDEX_NONE ? AirfieldSpots.FindRef(Raid.MeetField) : FVector2D::ZeroVector;
			Machine.Mesh = nullptr;
		}
		Gone(Machine.Mesh);
	}
	Gone(Raid.Shell);
	// What its bombs lit burns on after it has gone home, and the dust still hangs.
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	auto Keep = [&](const FTrueRaid::FStruck& Struck, double Lands, uint32 Own, double Size)
	{
		if (Lands <= Flight.Share && RaidHits.Num() < 240)
		{
			FRaidHit& Hit = RaidHits.AddDefaulted_GetRef();
			Hit.At = Struck.At;
			Hit.When = Now - (Flight.Share - Lands) * RaidShape::Lasts;
			Hit.Size = Size;
			Hit.Own = Own;
			Hit.bFire = Struck.bFire;
			Hit.bSea = Struck.bSea;
			Hit.Town = Flight.Sortie.Region;
		}
	};
	for (int32 K = 0; K < Raid.Plan.Bombs; ++K)
	{
		Keep(Raid.Struck[K], Raid.Plan.Bomb[K].Lands, Raid.Seed * 131u + K * 17u, 1.15);
	}
	for (int32 K = 0; K < Raid.Plan.Down; ++K)
	{
		Keep(Raid.Crashed[K], RaidShape::Strikes(Raid.Plan, K), Raid.Seed * 131u + 977u + K, 1.9);
	}
	Flight.True.Reset();
}

void ACampaignMapActor::FlyTrueRaid(FFlight& Flight, double Share, const FVector& Field0, const FVector& Aim)
{
	FTrueRaid& Raid = *Flight.True;
	const RaidShape::FPlan& Plan = Raid.Plan;
	const double U = UnitScale;
	// (where the raid lies on the table in this frame: its two ends may have come round the world, or its ships moved)
	const FVector Course = (Aim - Field0).GetSafeNormal2D();
	if (!Course.IsNearlyZero())
	{
		Raid.Course = Course;
		Raid.Abeam = FVector(-Course.Y, Course.X, 0.0);
	}
	Raid.Field = Field0;
	Raid.Rises = Aim.Z - Field0.Z;
	Raid.Stretch = FVector::Dist2D(Field0, Aim) / FMath::Max(Plan.Leg * U, 1.0);
	const double Laid = Field0.X * 3.0 + Field0.Y + Aim.X * 7.0 + Aim.Y * 5.0;
	if (Laid != Raid.StruckFrom)
	{
		// Where every bomb will strike: the ground under it, or the sea.
		Raid.StruckFrom = Laid;
		auto Under = [&](const RaidShape::FSpot& L, FTrueRaid::FStruck& Out)
		{
			const FVector2D On = WorldToMap(Raid.Spot(L, U));
			Out.bSea = GroundAt(WrapX(On.X), On.Y) <= 0.0f;
			Out.At = SurfacePoint(On.X, On.Y, 0.1);
		};
		int32 Fires = 0;
		for (int32 K = 0; K < Plan.Bombs; ++K)
		{
			Under(Plan.Bomb[K].To, Raid.Struck[K]);
			Raid.Struck[K].bFire = !Raid.Struck[K].bSea && Fires < Raid.Fires && RaidShape::Burns(Raid.Seed * 131u + K * 17u);
			Fires += Raid.Struck[K].bFire ? 1 : 0;
		}
		for (int32 K = 0; K < Plan.Down; ++K)
		{
			Under(RaidShape::Pose(Plan, Plan.Falling[K], RaidShape::Strikes(Plan, K) - 1.0e-5).At, Raid.Crashed[K]);
			Raid.Crashed[K].bFire = !Raid.Crashed[K].bSea;
		}
	}

	// ---- The machines, each moved to its place. A model is made when its machine is first to be seen, two of them a frame for all raids together. ----
	auto Read = [&](FTrueRaid::FKind& Kind)
	{
		if (!Kind.bRead)
		{
			Kind.bRead = true;
			if (Kind.Model.Vertices.Num() == 0)
			{
				Kind.Model.Vehicle(Kind.Name, FVector::ZeroVector, 1.0, 0.0, false);
			}
			for (FVector& Point : Kind.Model.Vertices) { Point *= Kind.Metre; }
			for (FColor& Coat : Kind.Model.Colors) { Coat = HighCoat(Coat, Raid.bNight ? 0.55f : 0.42f); }
		}
	};
	auto MakePlane = [&](const FMiniatureMesh& Model, const TArray<FVector>& Points, const TArray<FColor>& Coats, UMaterialInterface* Ink)
	{
		UProceduralMeshComponent* Plane = UTheaterStillMesh::Make(this, TEXT("RaidPlane"));
		Plane->SetupAttachment(Root);
		Plane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Plane->SetCastShadow(false); // (its shadow is a soft one, drawn on the ground: DrawTrueRaids. A sharp one so far below read as a second bomber.)
		Plane->CreateMeshSection(0, Points, Model.Triangles, Model.Normals, TArray<FVector2D>(), Coats, TArray<FProcMeshTangent>(), false);
		Plane->SetMaterial(0, Ink);
		Plane->RegisterComponent();
		return Plane;
	};
	auto Set = [&](FTrueRaid::FMachine& Machine, FTrueRaid::FKind& Kind, const RaidShape::FPose& Pose, double Roll)
	{
		Machine.bShown = Pose.bShown;
		if (Pose.bShown && !Machine.Mesh && RaidModelsLeft > 0)
		{
			--RaidModelsLeft;
			Read(Kind);
			if (Kind.Model.Vertices.Num() > 0)
			{
				Machine.Mesh = MakePlane(Kind.Model, Kind.Model.Vertices, Kind.Model.Colors, PieceMaterial);
			}
		}
		Machine.At = Raid.Spot(Pose.At, U);
		Machine.Aloft = Pose.Aloft;
		if (Pose.bShown && Pose.Aloft < 0.35)
		{
			// (on its wheels and just off them it goes by the ground of its field, which lies level; where there is none, by the ground there is)
			const FVector2D On = WorldToMap(Machine.At);
			const double Stands = FMath::Max(SurfacePoint(On.X, On.Y, Plan.Stands).Z, Raid.MeetField != INDEX_NONE ? Raid.Wheels : -1.0e12);
			Machine.At.Z = FMath::Lerp(Stands, FMath::Max(Machine.At.Z, Stands), FMath::SmoothStep(0.0, 0.35, Pose.Aloft));
		}
		if (Pose.bShown && !Pose.bFalling && Pose.Aloft > 0.0)
		{
			// (over the hills between a field and the height it flies at: never nearer to them than a unit and a half, and lifted to that by and by)
			const FVector2D On = WorldToMap(Machine.At);
			const double Aloft = Pose.Aloft < 1.0 ? FMath::SmoothStep(0.0, 0.4, Pose.Aloft) : FMath::SmoothStep(0.5, 1.0, Pose.Grown), Soft = (0.2 + 0.6 * Aloft) * U;
			const double Short = (SurfacePoint(On.X, On.Y, 0.3 + 1.2 * Aloft).Z - Machine.At.Z) / Soft;
			Machine.At.Z += Soft * (Short > 12.0 ? Short : FMath::Loge(1.0 + FMath::Exp(Short))) * FMath::SmoothStep(0.0, 0.06, Pose.Aloft);
		}
		Machine.Ahead = Raid.Way(Pose.Ahead).GetSafeNormal();
		Machine.Size = 0.5 * Pose.Grown * (&Kind == &Raid.Bomber ? Raid.Wings : 11.0 * Kind.Metre);
		if (!Machine.Mesh)
		{
			return;
		}
		if (Machine.Mesh->IsVisible() != Pose.bShown)
		{
			Machine.Mesh->SetVisibility(Pose.bShown);
		}
		if (Pose.bShown)
		{
			// (a model's front is toward -X)
			FVector Back = Raid.Way(Pose.Up);
			if (Roll != 0.0)
			{
				Back = Back.RotateAngleAxis(FMath::RadiansToDegrees(Roll), Machine.Ahead);
			}
			Machine.Mesh->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromXZ(-Machine.Ahead, Back).ToQuat(), Machine.At, FVector(Pose.Grown)));
		}
	};
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const double Jolted = Now - Raid.JoltAt;
	const double Jolt = Jolted >= 0.0 && Jolted < 0.6 ? Raid.JoltRoll * (1.0 - FMath::SmoothStep(0.0, 0.6, Jolted)) * FMath::Cos(Jolted * 19.0) : 0.0;
	for (int32 K = 0; K < Plan.Planes; ++K)
	{
		Set(Raid.Bombers[K], Raid.Bomber, RaidShape::Pose(Plan, K, Share), K == Raid.JoltOf ? Jolt : 0.0);
	}
	for (int32 K = 0; K < Raid.Guards; ++K)
	{
		Set(Raid.GuardAt[K], Raid.Guard, RaidShape::Guarded(Plan, Raid.Guards == 2 ? K * 2 : K, Share), 0.0);
	}
	for (int32 K = 0; K < Raid.Rivals; ++K)
	{
		Set(Raid.RivalAt[K], Raid.Rival, RaidShape::Meets(Plan, K, Share), 0.0);
	}

	// ---- What the rest of the map asks of a raid. ----
	Flight.Share = Share;
	const RaidShape::FPose Leader = RaidShape::Flown(Plan, 0, Share);
	Flight.At = Raid.Spot(Leader.At, U);
	Flight.Dir = Raid.Way(Leader.Ahead).GetSafeNormal2D();
	Flight.RivalAt = Raid.Rivals > 0 ? Raid.RivalAt[0].At : Flight.At;
	Flight.bEngaged = Raid.Rivals > 0 && RaidShape::Engaged(Share);
	if (!Flight.bStruck && Share >= FMath::Min(Plan.FirstLands, 0.68))
	{
		Flight.bStruck = true;
		// (heard where the player is looking on: the bombs of the raid's first group)
		if (Raid.bBombers && RaidHeldAt < 0.0 && Now - RaidHeardAt > 2.5 && FVector::Dist2D(Aim, LastAskedFocus) < 4500.0)
		{
			RaidHeardAt = Now;
			CampaignSounds::Play(this, TEXT("explosion"), 0.55f, 0.8f);
			CampaignSounds::PlayLater(this, TEXT("explosion"), 0.45f, 0.5f);
		}
	}
}

int32 ACampaignMapActor::RaidMachines(const FFlight& Flight, TArray<FVector>& Out, bool bSteady) const
{
	Out.Reset();
	if (Flight.True.IsValid())
	{
		const FTrueRaid& Raid = *Flight.True;
		for (int32 K = 0; K < Raid.Plan.Planes; ++K)
		{
			const int32 Lost = RaidShape::LostAs(Raid.Plan, K);
			if (bSteady)
			{
				// (one that is not in the air has the place of the one before it, and one that is going down is followed down)
				Out.Add(Raid.Bombers[K].bShown || K == 0 ? Raid.Bombers[K].At : Out[K - 1]);
			}
			else if (Raid.Bombers[K].bShown && (Lost < 0 || Flight.Share < Raid.Plan.FallsAt[Lost]))
			{
				Out.Add(Raid.Bombers[K].At);
			}
		}
	}
	return Out.Num();
}

void ACampaignMapActor::HoldInBeam(FFlight& Flight, const FVector& Held, float Light)
{
	if (!Flight.True.IsValid() || !BeamMaterial)
	{
		return;
	}
	FTrueRaid& Raid = *Flight.True;
	if (Light <= 0.03f || !Raid.Bomber.bRead)
	{
		if (Raid.Shell && Raid.Shell->IsVisible())
		{
			Raid.Shell->SetVisibility(false);
		}
		return;
	}
	const FTrueRaid::FMachine* Which = nullptr;
	for (const FTrueRaid::FMachine& Machine : Raid.Bombers)
	{
		if (Machine.bShown && Machine.Mesh && (!Which || FVector::DistSquared(Machine.At, Held) < FVector::DistSquared(Which->At, Held)))
		{
			Which = &Machine;
		}
	}
	if (!Which)
	{
		return;
	}
	if (!Raid.Shell)
	{
		// (Ruling 107.) The bomber again as a thin shell of light just off its skin: it shows pale, with its form still to be read.
		TArray<FVector> Skin = Raid.Bomber.Model.Vertices;
		for (int32 Point = 0; Point < Skin.Num(); ++Point)
		{
			Skin[Point] += Raid.Bomber.Model.Normals[Point] * (0.012 * UnitScale);
		}
		TArray<FColor> Pale;
		Pale.Init(FLinearColor(200.0f / 255.0f, 222.0f / 255.0f, 1.0f, 1.0f).ToFColor(false), Skin.Num());
		if (!Flight.LitInk)
		{
			Flight.LitInk = UMaterialInstanceDynamic::Create(BeamMaterial, this);
		}
		Raid.Shell = UTheaterStillMesh::Make(this, TEXT("RaidPlane"));
		Raid.Shell->SetupAttachment(Root);
		Raid.Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Raid.Shell->SetCastShadow(false);
		Raid.Shell->CreateMeshSection(0, Skin, Raid.Bomber.Model.Triangles, Raid.Bomber.Model.Normals, TArray<FVector2D>(), Pale, TArray<FProcMeshTangent>(), false);
		Raid.Shell->SetMaterial(0, Flight.LitInk);
		Raid.Shell->RegisterComponent();
	}
	Raid.Shell->SetRelativeTransform(Which->Mesh->GetRelativeTransform());
	if (!Raid.Shell->IsVisible())
	{
		Raid.Shell->SetVisibility(true);
	}
	Flight.LitInk->SetScalarParameterValue(TEXT("Strength"), 0.34f * Light);
}

void ACampaignMapActor::FireAtTrueRaid(FFlight& Flight, FRandomStream& Chance, double Ago, FVector& OutAt, double& OutWings)
{
	// A burst among them: over a wider piece of sky than the three were shot at in, more behind than ahead, and never in a machine.
	FTrueRaid& Raid = *Flight.True;
	const double Wings = Raid.Wings;
	const FVector Onward = Flight.Dir, Beside(-Onward.Y, Onward.X, 0.0);
	const double Ahead = Chance.FRandRange(-4.2f, 1.9f);
	const double Aside = Chance.FRandRange(-4.3f, 4.3f);
	const double Rise = Chance.FRandRange(-1.1f, 1.0f);
	OutWings = 0.92 * Wings;
	if (Ago > 0.0)
	{
		// (for a raid held still: at the place where they then were, and nobody is thrown over by it now)
		OutAt = Raid.Spot(RaidShape::Flown(Raid.Plan, 0, FMath::Max(Flight.Share - Ago / RaidShape::Lasts, 0.02)).At, UnitScale) + (Onward * Ahead + Beside * Aside + FVector(0.0, 0.0, Rise)) * Wings;
		return;
	}
	OutAt = Flight.At + (Onward * Ahead + Beside * Aside + FVector(0.0, 0.0, Rise)) * Wings;
	int32 Nearest = INDEX_NONE;
	double Near = 1.0e9;
	for (int32 Turn = 0; Turn < 2 * Raid.Plan.Planes; ++Turn) // (twice over: away from one may be toward the next)
	{
		const int32 K = Turn % Raid.Plan.Planes;
		if (!Raid.Bombers[K].bShown)
		{
			continue;
		}
		const FVector Off = OutAt - Raid.Bombers[K].At;
		const double Far = Off.Size();
		if (Far < 0.8 * Wings)
		{
			OutAt += (Far > 0.01 * Wings ? Off / Far : Beside) * (0.8 * Wings - Far);
		}
		if (Far < Near)
		{
			Near = Far;
			Nearest = K;
		}
	}
	// (the machine it went off beside is thrown over a little, away from it, and rights itself)
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Nearest != INDEX_NONE && Near < 1.3 * Wings && Now - Raid.JoltAt > 0.35)
	{
		Raid.JoltOf = Nearest;
		Raid.JoltAt = Now;
		Raid.JoltRoll = (FVector::DotProduct(OutAt - Raid.Bombers[Nearest].At, Beside) > 0.0 ? 1.0 : -1.0) * FMath::Lerp(0.16, 0.06, Near / (1.3 * Wings));
	}
}

bool ACampaignMapActor::RaidGunfire(const FFlight& Flight, int32 Gun, FVector& OutMuzzle, FVector& OutMark) const
{
	// The guns of a raid that is met: 0 to 3 a fighter's at a bomber, 4 to 6 a bomber's gunner at a fighter. Each keeps his
	// man for two seconds and a bit.
	const FTrueRaid& Raid = *Flight.True;
	TArray<FVector> Seen;
	if (RaidMachines(Flight, Seen) == 0 || Raid.Rivals == 0)
	{
		return false;
	}
	const int32 While = FMath::FloorToInt32(Flight.Share * RaidShape::Lasts * 0.45);
	if (Gun < 4)
	{
		if (Gun >= Raid.Rivals || !Raid.RivalAt[Gun].bShown || !RaidShape::Fights(Gun, Flight.Share))
		{
			return false;
		}
		OutMuzzle = Raid.RivalAt[Gun].At + Raid.RivalAt[Gun].Ahead * (0.3 * Raid.RivalAt[Gun].Size);
		OutMark = Seen[(Gun * 3 + While) % Seen.Num()];
		return true;
	}
	const int32 At = (Gun - 4 + While) % Raid.Rivals;
	if (!Raid.RivalAt[At].bShown || !RaidShape::Fights(At, Flight.Share))
	{
		return false;
	}
	OutMuzzle = Seen[((Gun - 4) * 2 + 1 + While) % Seen.Num()] + FVector(0.0, 0.0, 0.05 * Raid.Wings);
	OutMark = Raid.RivalAt[At].At;
	return true;
}

void ACampaignMapActor::DrawTrueRaids(const FRaidBrush& Brush)
{
	THEATER_SPEED_SCOPE(DrawTrueRaids);
	const double U = UnitScale;
	const bool bClose = Brush.Distance < 5200.0, bTop = Brush.Distance > 9000.0;
	const double Sees = Brush.Distance * 1.6 + 2500.0;
	const FVector Across(-Brush.Downwind.Y, Brush.Downwind.X, 0.0);
	// One place a bomb or a bomber struck, so many seconds ago. (All of them first, then drawn: how much of each one is drawn hangs on how many are younger.)
	struct FStrike
	{
		FVector At;
		double Age, Size;
		uint32 Own;
		bool bSea, bFire;
	};
	TArray<FStrike> Strikes;
	auto Hit = [&](const FVector& At, double Age, uint32 Own, double Size, bool bSea, bool bFire)
	{
		if (Age < 0.0 || FVector::DistSquared2D(At, Brush.Focus) > Sees * Sees || (Age > RaidShape::BurstLasts && !bFire))
		{
			return;
		}
		Strikes.Add({ At, Age, Size, Own, bSea, bFire });
	};
	auto DrawStrike = [&](const FStrike& Struck, int32 Younger)
	{
		const FVector At = Struck.At;
		const double Age = Struck.Age, Size = Struck.Size, Big = Size * U;
		const uint32 Own = Struck.Own;
		Brush.NewHeap(At);
		auto Puff = [&](RaidShape::EKindOfPuff Kind, double Along, double Aside, double Up, double Radius, double Red, double Green, double Blue, double Alpha, double Worn, uint32 Which)
		{
			const FVector Place = At + Brush.Downwind * (Along * Big) + Across * (Aside * Big) + FVector(0.0, 0.0, Up * Big);
			const FLinearColor Ink(static_cast<float>(Red), static_cast<float>(Green), static_cast<float>(Blue));
			if (Kind == RaidShape::Glow)
			{
				Brush.Light(Place, Radius * Big, Ink, static_cast<float>(Alpha));
			}
			else
			{
				Brush.Lump(Place, Radius * Big, Ink, static_cast<float>(Alpha), Worn, Which);
			}
		};
		if (Struck.bSea)
		{
			RaidShape::Splash(Age, Own, bClose, Puff);
			return;
		}
		RaidShape::Burst(Age, Own, bClose ? RaidShape::WholeOf(Younger) : 0.0, Puff);
		if (Struck.bFire)
		{
			const float Burns = static_cast<float>(RaidShape::FireAt(Age));
			if (Burns > 0.01f)
			{
				if (!bTop)
				{
					Brush.Blaze(At, static_cast<int32>(Own % 9973u), 0.66 * U * (Size > 1.5 ? 1.3 : 1.0), Burns);
				}
				TheaterMapSmoke::FPlume Smoke = TheaterMapSmoke::Burning();
				Smoke.Count = bTop ? 7 : 14;
				// (it climbs from the fire as the fire takes hold: about a unit and a quarter a second)
				// (and by night its fire lights it from below)
				Brush.Fume(At + FVector(0.0, 0.0, 0.5 * U), static_cast<int32>(Own % 9973u), 1.25 * U, Smoke, Burns, 1.3 * U * Age, 0.55f * Brush.Moon * Burns * static_cast<float>(RaidShape::Flickers(Brush.Now, Own % 97u)));
			}
		}
	};
	for (int32 K = RaidHits.Num() - 1; K >= 0; --K)
	{
		const FRaidHit& Kept = RaidHits[K];
		const double Age = Brush.Now - Kept.When;
		if (Age > (Kept.bFire ? RaidShape::FireLasts : RaidShape::BurstLasts))
		{
			RaidHits.RemoveAtSwap(K, EAllowShrinking::No);
			continue;
		}
		Hit(Kept.At, Age, Kept.Own, Kept.Size, Kept.bSea, Kept.bFire);
	}
	for (const FFlight& Flight : Flights)
	{
		if (!Flight.True.IsValid() || Flight.At.IsZero())
		{
			continue;
		}
		const FTrueRaid& Raid = *Flight.True;
		const RaidShape::FPlan& Plan = Raid.Plan;
		const double Share = Flight.Share;
		// Their shadows: soft, where the sun throws them. (By night the moon's are hardly there.)
		if (!bTop && Brush.Sun.Z < -0.05)
		{
			const float Dark = 0.40f * (1.0f - 0.75f * Brush.Moon);
			auto Under = [&](const FTrueRaid::FMachine& Machine)
			{
				if (!Machine.bShown)
				{
					return;
				}
				const FVector Level = Machine.Ahead.GetSafeNormal2D(), Beam(-Level.Y, Level.X, 0.0);
				// (over its own field, which lies higher than the land it was laid on)
				const double FieldZ = Machine.Aloft < 0.05 && Raid.MeetField != INDEX_NONE ? Raid.Wheels - 0.12 * U : -1.0e12;
				auto One = [&](double Along, double Aside, double Radius, float Alpha)
				{
					const FVector From = Machine.At + (Level * Along + Beam * Aside) * (2.0 * Machine.Size);
					const FVector2D First = WorldToMap(From);
					const double Floor = FMath::Max(SurfacePoint(First.X, First.Y, 0.0).Z, FieldZ);
					const FVector2D On = WorldToMap(From + Brush.Sun * (FMath::Max(From.Z - Floor, 0.0) / -Brush.Sun.Z));
					FVector Lies = SurfacePoint(On.X, On.Y, 0.3);
					Lies.Z = FMath::Max(Lies.Z, FieldZ);
					Brush.Shade(Lies, Radius * 2.0 * Machine.Size, Alpha);
				};
				One(0.0, 0.0, 0.30, Dark);
				One(-0.02, 0.26, 0.24, 0.8f * Dark);
				One(-0.02, -0.26, 0.24, 0.8f * Dark);
				One(-0.36, 0.0, 0.20, 0.6f * Dark);
			};
			for (int32 K = 0; K < Plan.Planes; ++K) { Under(Raid.Bombers[K]); }
			if (bClose)
			{
				for (int32 K = 0; K < Raid.Guards; ++K) { Under(Raid.GuardAt[K]); }
				for (int32 K = 0; K < Raid.Rivals; ++K) { Under(Raid.RivalAt[K]); }
			}
		}
		// The bombs as they fall, and what those do that have struck.
		for (int32 K = 0; K < Plan.Bombs; ++K)
		{
			const RaidShape::FBomb& Bomb = Plan.Bomb[K];
			if (Share < Bomb.Left)
			{
				continue;
			}
			if (Share < Bomb.Lands)
			{
				if (bClose)
				{
					RaidShape::FSpot Points;
					const FVector At = Raid.Spot(RaidShape::BombAt(Bomb, Share, Points), U);
					Brush.Streak(At, Raid.Way(Points), FMath::Max(0.115 * Raid.Wings, 0.0012 * Brush.Distance), FMath::Max(0.025 * Raid.Wings, 0.00042 * Brush.Distance), FLinearColor(0.024f, 0.025f, 0.021f), 0.95f);
				}
				continue;
			}
			Hit(Raid.Struck[K].At, (Share - Bomb.Lands) * RaidShape::Lasts, Raid.Seed * 131u + K * 17u, 1.15, Raid.Struck[K].bSea, Raid.Struck[K].bFire);
		}
		for (int32 K = 0; K < Plan.Down; ++K)
		{
			Hit(Raid.Crashed[K].At, (Share - RaidShape::Strikes(Plan, K)) * RaidShape::Lasts, Raid.Seed * 131u + 977u + K, 1.9, Raid.Crashed[K].bSea, Raid.Crashed[K].bFire);
		}
		// A machine that has been hit trails smoke: one all the way home, one all the way down, burning.
		for (int32 K = 0; K < Plan.Planes; ++K)
		{
			const int32 Lost = RaidShape::LostAs(Plan, K);
			const bool bDown = Lost >= 0;
			if (!bDown && K != Plan.Trailing)
			{
				continue;
			}
			const double From = bDown ? Plan.FallsAt[Lost] : RaidShape::TrailsFrom, To = bDown ? RaidShape::Strikes(Plan, Lost) : 1.0;
			const double Rate = 11.0;
			const int32 Many = (bDown ? 26 : 22) / (bTop ? 2 : 1);
			const double Every = (bTop ? 2.0 : 1.0) / Rate;
			if (Share < From || (Share - To) * RaidShape::Lasts > Many * Every)
			{
				continue;
			}
			Brush.NewHeap(Raid.Bombers[K].At);
			const double Clock = Share * RaidShape::Lasts;
			const int64 Beat = FMath::FloorToInt64(Clock / Every);
			const float Home = 1.0f - static_cast<float>(FMath::SmoothStep(0.90, 0.99, Share));
			for (int32 J = Many - 1; J >= 0; --J)
			{
				const double Ago = Clock - (Beat - J) * Every, Then = Share - Ago / RaidShape::Lasts;
				if (Then < From || Then > To)
				{
					continue;
				}
				const RaidShape::FPose Was = RaidShape::Pose(Plan, K, Then);
				if (!Was.bShown)
				{
					continue;
				}
				const double Age = Ago / (Many * Every), Hot = bDown ? FMath::Exp(-17.0 * Age) : 0.0;
				const FVector At = Raid.Spot(Was.At, U) - Raid.Way(Was.Ahead) * (0.25 * Raid.Wings) + Brush.Downwind * (0.35 * U * Ago) + FVector(0.0, 0.0, 0.25 * U * Ago);
				const float Thick = Home * (bDown ? 0.95f : 0.70f) * static_cast<float>((1.0 - FMath::SmoothStep(0.45, 1.0, Age)) * FMath::SmoothStep(0.0, 0.03, Age));
				const FLinearColor Ink(static_cast<float>(0.05 + 0.07 * Age + 1.10 * Hot), static_cast<float>(0.045 + 0.065 * Age + 0.38 * Hot), static_cast<float>(0.042 + 0.06 * Age + 0.08 * Hot));
				Brush.Lump(At, (bDown ? 0.22 + 0.50 * Age : 0.12 + 0.42 * Age) * Raid.Wings, Ink, Thick, 0.1 + 0.7 * Age, static_cast<uint32>((Beat - J) * 7 + K));
			}
			if (bDown && Share < To && Raid.Bombers[K].bShown)
			{
				const FTrueRaid::FMachine& Machine = Raid.Bombers[K];
				// (by night a real lamp lights what she falls toward, and a strong disc of light round her would read as fog)
				Brush.Light(Machine.At, 0.50 * Raid.Wings, FLinearColor(1.0f, 0.4f, 0.1f), FMath::Lerp(0.30f, 0.10f, Brush.Moon));
				// (the flames stream back from an engine along the way she has come, as the wind of her fall lays them)
				const FVector Back = -Machine.Ahead, Wing = FVector(-Machine.Ahead.Y, Machine.Ahead.X, 0.0).GetSafeNormal() * (K % 2 ? 0.15 : -0.15);
				const double Lies = FMath::Atan2(FVector::DotProduct(Back, Brush.Right), FVector::DotProduct(Back, Brush.Up));
				for (int32 J = 3; J >= 0; --J)
				{
					const int32 Flick = FMath::FloorToInt32(Brush.Now * 14.0) + J;
					Brush.Tongue(Machine.At + (Wing + Back * (0.10 + 0.17 * J)) * Raid.Wings, (0.12 - 0.012 * J) * Raid.Wings, (0.22 + 0.03 * (Flick % 3)) * Raid.Wings, Lies + 0.22 * FMath::Sin(J * 2.1 + Brush.Now * 9.0), 12 + Flick % 4, 0.95f - 0.17f * J);
				}
			}
			// The men who get out of her, under their parachutes.
			if (bDown && bClose)
			{
				for (int32 J = 0; J < RaidShape::Chutes; ++J)
				{
					RaidShape::FSpot Hangs;
					double Aged = 0.0;
					const float Seen = static_cast<float>(RaidShape::Chute(Plan, Lost, J, Share, Hangs, Aged));
					if (Seen > 0.01f)
					{
						const FVector At = Raid.Spot(Hangs, U) + Brush.Downwind * (0.45 * U * Aged);
						const double Wide = FMath::Max(0.115 * Raid.Wings, 0.0012 * Brush.Distance), Swings = 0.30 * FMath::Sin(1.9 * Brush.Now + 2.1 * J + Lost);
						// (the man on his lines, swinging; and over him the cloth, lit on top and dark where one looks up into it)
						const FVector Hung = (Across * Swings - FVector::UpVector).GetSafeNormal(), Side = FVector::CrossProduct(Hung, FVector::CrossProduct(Across, Hung)).GetSafeNormal();
						const FVector Man = At + Hung * (2.3 * Wide);
						for (const double Hand : { -0.8, 0.0, 0.8 })
						{
							const FVector Rim = At + Side * (Hand * Wide) + Hung * (0.25 * Wide);
							Brush.Streak((Rim + Man) * 0.5, (Man - Rim).GetSafeNormal(), 0.5 * FVector::Dist(Rim, Man), 0.05 * Wide, FLinearColor(0.10f, 0.10f, 0.09f), 0.55f * Seen);
						}
						Brush.Streak(Man, Hung, 0.42 * Wide, 0.17 * Wide, FLinearColor(0.03f, 0.03f, 0.03f), 0.9f * Seen);
						Brush.Streak(At, Side, Wide, 0.72 * Wide, FLinearColor(0.60f, 0.59f, 0.54f), 0.95f * Seen);
						Brush.Streak(At + Hung * (0.42 * Wide), Side, 0.80 * Wide, 0.20 * Wide, FLinearColor(0.20f, 0.20f, 0.18f), 0.6f * Seen);
						Brush.Streak(At - Hung * (0.18 * Wide) - Side * (0.22 * Wide), Side, 0.50 * Wide, 0.24 * Wide, FLinearColor(0.86f, 0.85f, 0.79f), 0.8f * Seen);
					}
				}
			}
		}
	}
	Strikes.Sort([](const FStrike& A, const FStrike& B) { return A.Age != B.Age ? A.Age < B.Age : A.Own < B.Own; });
	for (int32 K = 0; K < Strikes.Num(); ++K) { DrawStrike(Strikes[K], K); }
}
