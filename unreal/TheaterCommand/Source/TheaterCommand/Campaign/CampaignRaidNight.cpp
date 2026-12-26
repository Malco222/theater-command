#include "Campaign/CampaignMapActor.h"

#include "Campaign/CampaignRaids.h"
#include "Campaign/MapRaidNight.h"
#include "Campaign/TheaterSpeed.h"
#include "Components/PointLightComponent.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

/*
 * (Release 2, tc.Map.TrueRaid with tc.Look.NightRaid.) What a raid lights by night. MapRaidNight.h says where every flare
 * and every round is, without Unreal; this lights the table with it. The flares and the tracer are light added over the
 * scene, on a mesh of their own. What they and the fires throw on the houses is the engine's: up to eight point lights
 * without shadows, made when they are first wanted and hidden again when nothing burns, so that by day and with no raid
 * they cost nothing. (Campaign/CampaignRaids.cpp flies the raid and draws its bombs, its fires and its smoke.)
 */

namespace
{
	namespace RaidShape = TheaterMapRaid;

	TAutoConsoleVariable<int32> CVarRaidLamps(
		TEXT("tc.Map.RaidLamps"), RaidShape::MostLamps,
		TEXT("How many real lamps a raid by night may light on the campaign map: its fires, the flash of its bombs, its flares, a bomber in flames (8 at most). 0: none; the town's painted firelight comes back whole."));

	/** M_Beam's own strength for them: a flare's heart is three times as bright as white, and a point's colour holds no more than one. */
	constexpr float LightInk = 4.0f;

	/** One lamp that is wanted now, in the world. */
	struct FWanted
	{
		FVector At = FVector::ZeroVector;
		double Candela = 0.0, Reach = 0.0;
		FLinearColor Colour = FLinearColor::White;
	};

	/** The fires of one side of one town, as one lamp. */
	struct FBurningSide
	{
		int32 Town = INDEX_NONE, Side = 0;
		FVector Sum = FVector::ZeroVector;
		double Weight = 0.0;
	};

	/** Light added over the scene, laid down for one frame. */
	struct FAddedLight
	{
		TArray<FVector> Points, Normals;
		TArray<int32> Triangles;
		TArray<FVector2D> UVs;
		TArray<FColor> Colours;
		TArray<FProcMeshTangent> Tangents;

		int32 Point(const FVector& At, const FLinearColor& Colour, double Strong)
		{
			FLinearColor Laid = Colour;
			Laid.A = static_cast<float>(Strong / LightInk);
			Points.Add(At);
			Normals.Add(FVector::UpVector);
			UVs.Add(FVector2D::ZeroVector);
			Colours.Add(Laid.GetClamped().ToFColor(false));
			Tangents.Emplace(FVector(0.0, 1.0, 0.0), false);
			return Points.Num() - 1;
		}

		/** An oval of light: whole over the inner part of it, nothing at its rim. */
		void Oval(const FVector& At, const FVector& AxisA, const FVector& AxisB, const FLinearColor& Colour, double Strong, double Whole, int32 Spokes)
		{
			if (Strong <= 0.01)
			{
				return;
			}
			const int32 Middle = Point(At, Colour, Strong);
			for (int32 K = 0; K < Spokes; ++K)
			{
				const double Angle = UE_DOUBLE_TWO_PI * K / Spokes;
				const FVector Out = AxisA * FMath::Cos(Angle) + AxisB * FMath::Sin(Angle);
				Point(At + Out * Whole, Colour, Whole > 0.0 ? Strong : 0.0);
				if (Whole > 0.0)
				{
					Point(At + Out, Colour, 0.0);
				}
				else
				{
					Points.Last() = At + Out;
				}
			}
			const int32 Step = Whole > 0.0 ? 2 : 1;
			for (int32 K = 0; K < Spokes; ++K)
			{
				const int32 Here = Middle + 1 + K * Step, Next = Middle + 1 + ((K + 1) % Spokes) * Step;
				Triangles.Append({ Middle, Here, Next });
				if (Step == 2)
				{
					Triangles.Append({ Here, Here + 1, Next + 1, Here, Next + 1, Next });
				}
			}
		}
	};
}

void ACampaignMapActor::PutOutRaidLamps()
{
	for (const TWeakObjectPtr<UPointLightComponent>& Kept : RaidLamps)
	{
		UPointLightComponent* Lamp = Kept.Get();
		if (Lamp && Lamp->IsVisible())
		{
			Lamp->SetIntensity(0.0f);
			Lamp->SetVisibility(false);
		}
	}
	if (RaidLightMesh && RaidLightMesh->GetNumSections() > 0)
	{
		RaidLightMesh->ClearAllMeshSections();
	}
	if (TownsLamped.Num() > 0)
	{
		TownsLamped.Reset();
	}
}

void ACampaignMapActor::LightTrueRaids(const FRaidBrush& Brush)
{
	THEATER_SPEED_SCOPE(LightTrueRaids);
	const double U = UnitScale;
	// (nothing by day, all of it once it is dark; and nothing from so high up that a town is a mark)
	const double Dark = FMath::SmoothStep(0.25, 0.85, static_cast<double>(Brush.Moon)) * (1.0 - FMath::SmoothStep(9000.0, 13000.0, Brush.Distance));
	if (Dark <= 0.01)
	{
		PutOutRaidLamps();
		return;
	}
	const double Sees = Brush.Distance * 1.2 + 1500.0;
	auto Seen = [&](const FVector& At) { return FVector::DistSquared2D(At, Brush.Focus) < Sees * Sees; };
	const double Point = 0.00037 * Brush.Distance; // (a point of the screen)
	TArray<FWanted, TInlineAllocator<RaidShape::MostLamps>> Wanted;
	const int32 Most = FMath::Clamp(CVarRaidLamps.GetValueOnGameThread(), 0, RaidShape::MostLamps);
	auto Ask = [&](const FVector& At, double Candela, double Reach, const FLinearColor& Colour)
	{
		if (Wanted.Num() < Most && Candela > 0.004 && Seen(At))
		{
			// (never in a hill: the middle of a town's fires can lie under the slope between them)
			const FVector2D Under = WorldToMap(At);
			Wanted.Add(FWanted{ FVector(At.X, At.Y, FMath::Max(At.Z, SurfacePoint(Under.X, Under.Y, 0.0).Z + 10.0)), Candela * Dark, Reach, Colour });
		}
	};
	const FLinearColor FireInk(1.0f, 0.34f, 0.075f);
	FAddedLight Light;

	// ---- What burns and what has just gone off. The fires of a town are one lamp for each half of it: a dozen lamps close
	// together light no more than two well placed, and the half that is hit less stays darker. ----
	TArray<FBurningSide, TInlineAllocator<8>> Sides;
	TArray<FWanted, TInlineAllocator<4>> Wrecks;
	TArray<TPair<double, FVector>, TInlineAllocator<8>> Bursts;
	auto Hit = [&](const FVector& At, double Age, uint32 Own, double Size, bool bSea, bool bFire, int32 Town)
	{
		if (bSea || Age < 0.0 || !Seen(At))
		{
			return;
		}
		const double Went = RaidShape::Flash(Age);
		if (Went > 0.02)
		{
			Bursts.Emplace(Went, At);
		}
		const double Burns = bFire ? RaidShape::FireAt(Age) : 0.0;
		if (Burns <= 0.01)
		{
			return;
		}
		if (Size > 1.5)
		{
			// (a bomber that came down: a fire of its own, often out in the fields)
			Wrecks.Add(FWanted{ At + FVector(0.0, 0.0, 18.0), 1.65 * Burns * RaidShape::Flickers(Brush.Now, Own % 97u), 170.0, FireInk });
			return;
		}
		// (north or south of the town's middle: the same half whichever turn of the world the raid is flown in)
		const int32 Side = Data.Regions.IsValidIndex(Town) && At.X < SurfacePoint(Data.Regions[Town].Center.X, Data.Regions[Town].Center.Y, 0.0).X ? 0 : 1;
		FBurningSide* Its = Sides.FindByPredicate([&](const FBurningSide& One) { return One.Town == Town && One.Side == Side && FVector::DistSquared2D(One.Sum / One.Weight, At) < FMath::Square(60.0 * U); });
		if (!Its)
		{
			Its = &Sides.AddDefaulted_GetRef();
			Its->Town = Town;
			Its->Side = Side;
		}
		Its->Sum += At * Burns;
		Its->Weight += Burns;
	};
	for (const FRaidHit& Kept : RaidHits)
	{
		Hit(Kept.At, Brush.Now - Kept.When, Kept.Own, Kept.Size, Kept.bSea, Kept.bFire, Kept.Town);
	}
	for (const FFlight& Flight : Flights)
	{
		if (!Flight.True.IsValid() || Flight.At.IsZero())
		{
			continue;
		}
		const FTrueRaid& Raid = *Flight.True;
		const int32 Town = Flight.Sortie.Region;
		for (int32 K = 0; K < Raid.Plan.Bombs; ++K)
		{
			Hit(Raid.Struck[K].At, (Flight.Share - Raid.Plan.Bomb[K].Lands) * RaidShape::Lasts, Raid.Seed * 131u + K * 17u, 1.15, Raid.Struck[K].bSea, Raid.Struck[K].bFire, Town);
		}
		for (int32 K = 0; K < Raid.Plan.Down; ++K)
		{
			Hit(Raid.Crashed[K].At, (Flight.Share - RaidShape::Strikes(Raid.Plan, K)) * RaidShape::Lasts, Raid.Seed * 131u + 977u + K, 1.9, Raid.Crashed[K].bSea, Raid.Crashed[K].bFire, Town);
		}
	}

	// ---- The flares over the town and the light guns round it: a raid of several groups has them once. ----
	for (const FFlight& Flight : Flights)
	{
		if (!Flight.True.IsValid() || Flight.At.IsZero() || !Flight.True->bNight || !Flight.True->bLeads || !Data.Regions.IsValidIndex(Flight.Sortie.Region))
		{
			continue;
		}
		const FTrueRaid& Raid = *Flight.True;
		const RaidShape::FPlan& Plan = Raid.Plan;
		const FCampaignRegion& Town = Data.Regions[Flight.Sortie.Region];
		const double Houses = TownRadius(Flight.Sortie.Region);
		if (Flight.Sortie.bBombers)
		{
			FVector Sum = FVector::ZeroVector;
			double Burning = 0.0;
			for (int32 K = 0; K < RaidShape::Flares; ++K)
			{
				RaidShape::FSpot Hangs;
				double Aged = 0.0;
				const double Lit = RaidShape::Flare(Plan, Raid.Seed, K, Flight.Share, Houses, Hangs, Aged);
				if (Lit <= 0.01)
				{
					continue;
				}
				const FVector At = Raid.Spot(Hangs, U) + Brush.Downwind * (0.30 * U * Aged);
				Sum += At * Lit;
				Burning += Lit;
				if (!Seen(At))
				{
					continue;
				}
				// (a thread of its smoke stands over it)
				Brush.NewHeap(At);
				const double Every = 0.13;
				for (int32 J = 9; J >= 1; --J)
				{
					const double Back = J * Every + FMath::Fmod(Aged, Every);
					if (Back <= Aged)
					{
						const FVector Then = At + FVector(0.0, 0.0, 0.82 * U * Back) + Brush.Downwind * (0.25 * U * Back * Back);
						Brush.Lump(Then, (0.07 + 0.13 * Back) * U, FLinearColor(0.62f, 0.60f, 0.55f), static_cast<float>(0.30 * Lit * (1.0 - Back / 1.45)), 0.5, static_cast<uint32>(K * 97 + FMath::RoundToInt32((Aged - Back) / Every)));
					}
				}
				const double Wide = FMath::Max(1.5 * U, 15.0 * Point), Heart = FMath::Max(0.24 * U, 3.4 * Point);
				Light.Oval(At, Brush.Right * Wide, Brush.Up * Wide, FLinearColor(1.0f, 0.86f, 0.62f), 0.20 * Lit * Dark, 0.0, 14);
				Light.Oval(At, Brush.Right * Heart, Brush.Up * Heart, FLinearColor(1.0f, 0.95f, 0.84f), 3.2 * Lit * Dark, 0.0, 10);
			}
			if (Burning > 0.01)
			{
				// (one lamp for them all, in the middle of them: six crossed lights would light every wall from every side)
				const FVector At = Sum / Burning;
				const FVector2D Under = WorldToMap(At);
				const double Stands = FMath::Max(At.Z - SurfacePoint(Under.X, Under.Y, 0.0).Z, 20.0);
				Ask(At, 0.84 * FMath::Min(Burning, 6.0) * Stands / 80.0, 420.0, FLinearColor(1.0f, 0.93f, 0.82f));
			}
		}
		int32 Flak = 0;
		for (const FFlight& Other : Flights)
		{
			Flak = Other.Sortie.Region == Flight.Sortie.Region ? FMath::Max(Flak, Other.Sortie.Flak) : Flak;
		}
		const int32 Of = Brush.Distance < 7000.0 ? RaidShape::Batteries(Flak) : 0;
		const FVector2D Laid(OverSeam() ? NearX(Town.Center.X, WorldToMap(Flight.At).X) : Town.Center.X, Town.Center.Y);
		const FVector Middle = SurfacePoint(Laid.X, Laid.Y, 0.0);
		for (int32 K = 0; K < Of; ++K)
		{
			const RaidShape::FBattery Guns = RaidShape::Battery(Raid.Seed, K, Of);
			const FVector2D Foot = WorldToMap(Middle + (Raid.Course * FMath::Cos(Guns.Angle) + Raid.Abeam * FMath::Sin(Guns.Angle)) * ((Houses + 1.6) * U));
			if (GroundAt(WrapX(Foot.X), Foot.Y) <= 0.0f)
			{
				continue; // (no guns in the harbour)
			}
			const FVector Stand = SurfacePoint(Foot.X, Foot.Y, 0.1), Off = Stand - Raid.Field;
			if (!Seen(Stand))
			{
				continue;
			}
			RaidShape::FSpot From{ FVector::DotProduct(Off, Raid.Course) / (U * Raid.Stretch), FVector::DotProduct(Off, Raid.Abeam) / (U * Raid.Stretch), 0.0 };
			From.Z = (Off.Z - Raid.Rises * FMath::Clamp(From.X / FMath::Max(Plan.Leg, 1.0), 0.0, 1.0)) / U;
			const FLinearColor Glow = Guns.bRed ? FLinearColor(1.0f, 0.30f, 0.10f) : FLinearColor(1.0f, 0.74f, 0.22f), Core = Guns.bRed ? FLinearColor(1.0f, 0.70f, 0.36f) : FLinearColor(1.0f, 0.92f, 0.43f);
			const double Long = FMath::Max(0.40 * U, 3.2 * Point), Thin = FMath::Max(0.028 * U, 0.62 * Point);
			bool bFiring = false;
			RaidShape::Tracer(Plan, Raid.Seed, K, Of, Flight.Share, From, [&](const RaidShape::FSpot& Flies, const RaidShape::FSpot& Points, double Bright, bool)
			{
				const FVector At = Raid.Spot(Flies, U), Way = Raid.Way(Points), Sight = (At - Brush.Eye).GetSafeNormal();
				const FVector Side = FVector::CrossProduct(Way, Sight).GetSafeNormal(), Onward = FVector::CrossProduct(Sight, Side);
				Light.Oval(At, Way * Long + Onward * (1.3 * Thin), Side * (2.6 * Thin), Glow, 0.45 * Bright * Dark, 0.41, 8);
				Light.Oval(At, Way * (0.8 * Long) + Onward * (0.5 * Thin), Side * Thin, Core, 1.9 * Bright * Dark, 0.41, 8);
				bFiring |= Bright < 1.0 && FVector::DistSquared(At, Stand) < FMath::Square(1.2 * U);
			});
			if (bFiring)
			{
				Light.Oval(Stand + FVector(0.0, 0.0, 0.4 * U), Brush.Right * (0.55 * U), Brush.Up * (0.55 * U), FLinearColor(1.0f, 0.62f, 0.26f), 0.8 * Dark, 0.0, 10);
			}
		}
	}

	// ---- Who gets a lamp, the greatest first: the fires, the bombs that have just gone off, a bomber in flames, a wreck, a shell. ----
	Sides.Sort([](const FBurningSide& A, const FBurningSide& B) { return A.Weight > B.Weight; });
	if (Most > 0)
	{
		TownsLamped.Reset();
	}
	int32 Lit = 0;
	for (const FBurningSide& Its : Sides)
	{
		if (++Lit > 3)
		{
			break;
		}
		Ask(Its.Sum / Its.Weight + FVector(0.0, 0.0, 44.0), 3.4 * FMath::Pow(FMath::Min(Its.Weight, 8.0), 0.6) * RaidShape::Flickers(Brush.Now, 3.0 + 5.0 * Its.Side + Its.Town), 380.0, FireInk);
		if (Most > 0)
		{
			float& Of = TownsLamped.FindOrAdd(Its.Town);
			Of = FMath::Min(Of + static_cast<float>(Dark * FMath::Min(0.5 * Its.Weight, 1.0)), 1.0f);
		}
	}
	Bursts.Sort([](const TPair<double, FVector>& A, const TPair<double, FVector>& B) { return A.Key > B.Key; });
	for (int32 K = 0; K < FMath::Min(Bursts.Num(), 3); ++K)
	{
		Ask(Bursts[K].Value + FVector(0.0, 0.0, 24.0), 3.4 * Bursts[K].Key, 260.0, FLinearColor(1.0f, 0.72f, 0.38f));
	}
	for (const FFlight& Flight : Flights)
	{
		if (!Flight.True.IsValid() || Flight.At.IsZero())
		{
			continue;
		}
		const FTrueRaid& Raid = *Flight.True;
		for (int32 K = 0; K < Raid.Plan.Planes; ++K)
		{
			const int32 Lost = RaidShape::LostAs(Raid.Plan, K);
			if (Lost >= 0 && Raid.Bombers[K].bShown && Flight.Share >= Raid.Plan.FallsAt[Lost] && Flight.Share < RaidShape::Strikes(Raid.Plan, Lost))
			{
				// (just under her)
				Ask(Raid.Bombers[K].At - FVector(0.0, 0.0, 6.0), 1.8 * RaidShape::Flickers(Brush.Now, K), 230.0, FLinearColor(1.0f, 0.42f, 0.12f));
			}
		}
	}
	for (const FWanted& Wreck : Wrecks)
	{
		Ask(Wreck.At, Wreck.Candela, Wreck.Reach, Wreck.Colour);
	}
	{
		const FFlakBurst* Newest = nullptr;
		for (const FFlakBurst& Burst : FlakBursts)
		{
			Newest = Burst.bTorn && Brush.Now - Burst.Born >= 0.0 && Brush.Now - Burst.Born < 0.085 && (!Newest || Burst.Born > Newest->Born) ? &Burst : Newest;
		}
		if (Newest)
		{
			Ask(Newest->At, 0.34, 130.0, FLinearColor(1.0f, 0.62f, 0.30f));
		}
	}

	// ---- The lamps themselves. ----
	while (RaidLamps.Num() < Wanted.Num())
	{
		// (made as the battles' own lamps are: without shadows, by candelas, falling off as the square)
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetupAttachment(Root);
		Lamp->SetUsingAbsoluteLocation(true);
		Lamp->SetCastShadows(false);
		Lamp->IntensityUnits = ELightUnits::Candelas;
		Lamp->bUseInverseSquaredFalloff = true;
		Lamp->SetSpecularScale(0.5f);
		Lamp->SetIntensity(0.0f);
		Lamp->RegisterComponent();
		RaidLamps.Add(Lamp);
	}
	for (int32 K = 0; K < RaidLamps.Num(); ++K)
	{
		UPointLightComponent* Lamp = RaidLamps[K].Get();
		if (!Lamp)
		{
			continue;
		}
		if (K >= Wanted.Num())
		{
			Lamp->SetIntensity(0.0f);
			continue;
		}
		const FWanted& Its = Wanted[K];
		if (!Lamp->IsVisible())
		{
			Lamp->SetVisibility(true);
		}
		Lamp->SetWorldLocation(Its.At);
		Lamp->SetLightColor(Its.Colour);
		Lamp->SetAttenuationRadius(static_cast<float>(Its.Reach));
		Lamp->SetIntensity(static_cast<float>(Its.Candela));
	}
	if (!RaidLightMesh)
	{
		return;
	}
	if (!RaidLightInk && BeamMaterial)
	{
		RaidLightInk = UMaterialInstanceDynamic::Create(BeamMaterial, this);
		RaidLightInk->SetScalarParameterValue(TEXT("Strength"), LightInk);
		RaidLightMesh->SetCastShadow(false);
		RaidLightMesh->SetTranslucentSortPriority(4); // (over the searchlights)
	}
	if (Light.Triangles.Num() == 0 || !RaidLightInk)
	{
		if (RaidLightMesh->GetNumSections() > 0)
		{
			RaidLightMesh->ClearAllMeshSections();
		}
		return;
	}
	RaidLightMesh->CreateMeshSection(0, Light.Points, Light.Triangles, Light.Normals, Light.UVs, Light.Colours, Light.Tangents, false);
	RaidLightMesh->SetMaterial(0, RaidLightInk);
}
