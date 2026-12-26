#include "Campaign/CampaignFlakPits.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignRaids.h"
#include "Campaign/TheaterSpeed.h"
#include "Campaign/TheaterStillMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

/*
 * (Release 2, tc.Look.FlakRing; Brian, 24 November 2026: "i also don't see any anti aircraft guns around the cities for
 * flak".) The heavy guns round a town and the men who serve them. Where the pits stand is ShowBuildings' (the flak ring,
 * CampaignMapActor.cpp), which lays their earth and their bags with the town's other works; what they look like is
 * CampaignFlakPits.h; their flash, their smoke and the dust of a shot are DrawFlakFire's, below.
 *
 * Here the guns and the men are laid by themselves, a town at a time, where the eye is near enough to know a man from a
 * post; and while bombers come over, a town's guns turn after the leader, each a little on its own, and are thrown back
 * as they fire. Then they lie still again. A gun that turns is laid afresh every frame (nine guns at the most, some
 * three thousand triangles); a gun at rest is a still model like the houses, and costs no work at all.
 */

namespace RaidShape = TheaterMapRaid;

namespace
{
	/** From how far off the men and the barrels are drawn (the camera's distance, in the world's units): beyond it a man is hardly more than a point high. */
	constexpr double GunsSeenTo = 9000.0;
	/** How fast a gun turns after a raid and how fast it goes back to its rest, in degrees a second, and how fast it is raised. */
	constexpr double TurnsAt = 95.0, RaisedAt = 55.0, RestsAt = 26.0;
	/** From when to when they are laid on a raid, as shares of its flight: from its first being heard of, so that the far side of the ring has turned round when it is time to fire. */
	constexpr double LaidFrom = 0.05, LaidTo = 0.72;

	/** One part of a gun laid where it stands now: Bore is where it points, Kick how far it is thrown back along that. */
	void LayPart(const FMiniatureMesh& Part, const FVector& At, const FVector& Bore, FMiniatureMesh& Into)
	{
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Bore).GetSafeNormal();
		const FVector Over = FVector::CrossProduct(Bore, Side);
		const int32 First = Into.Vertices.Num();
		if (First == 0)
		{
			// (nine guns at the most, each of two parts)
			Into.Vertices.Reserve(18 * Part.Vertices.Num());
			Into.Normals.Reserve(18 * Part.Vertices.Num());
			Into.Colors.Reserve(18 * Part.Vertices.Num());
			Into.Triangles.Reserve(18 * Part.Triangles.Num());
		}
		for (int32 Point = 0; Point < Part.Vertices.Num(); ++Point)
		{
			const FVector& P = Part.Vertices[Point];
			const FVector& N = Part.Normals[Point];
			Into.Vertices.Add(At + Bore * P.X + Side * P.Y + Over * P.Z);
			Into.Normals.Add(Bore * N.X + Side * N.Y + Over * N.Z);
		}
		Into.Colors.Append(Part.Colors);
		for (const int32 Corner : Part.Triangles)
		{
			Into.Triangles.Add(First + Corner);
		}
	}

	/** The nearest way round from one bearing to another, no further than Most. */
	double Toward(double From, double To, double Most)
	{
		const double Between = FMath::Fmod(FMath::Fmod(To - From, 360.0) + 540.0, 360.0) - 180.0;
		return From + FMath::Clamp(Between, -Most, Most);
	}
}

void ACampaignMapActor::TendFlakGuns(double CameraDistance, const FVector& CameraFocus)
{
	if (FlakGuns.Num() == 0 && FlakStands.Num() == 0)
	{
		return;
	}
	THEATER_SPEED_SCOPE(TendFlakGuns);
	auto Gone = [](TObjectPtr<UProceduralMeshComponent>& Mesh)
	{
		if (Mesh)
		{
			Mesh->DestroyComponent();
			Mesh = nullptr;
		}
	};
	for (auto Each = FlakStands.CreateIterator(); Each; ++Each)
	{
		if (!FlakGuns.Contains(Each.Key()))
		{
			Gone(Each.Value().Crews);
			Gone(Each.Value().Guns);
			Gone(Each.Value().Turning);
			Each.RemoveCurrent();
		}
	}
	const double S = FlakPits::Metre * UnitScale;
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const double Passed = GetWorld() ? FMath::Clamp(static_cast<double>(GetWorld()->GetDeltaSeconds()), 0.0, 0.1) : 0.016;
	const double Span = OverSeam() ? Data.WorldWidth * UnitScale : 0.0;
	auto Bored = [](double Turned, double Raised)
	{
		const double High = FMath::DegreesToRadians(Raised);
		return FlakPits::Out(Turned, FMath::Cos(High), FMath::Sin(High));
	};
	// (in the turn of the world nearest the eye, as all that moves on the table; and seen only from near by)
	auto AsideOf = [&](const FFlakGun& Gun) { return Span > 0.0 ? FMath::RoundToDouble((CameraFocus.Y - Gun.Pivot.Y) / Span) * Span : 0.0; };
	auto FarOf = [&](const FFlakGun& Gun) { return FVector::Dist2D(Gun.Pivot + FVector(0.0, AsideOf(Gun), 0.0), CameraFocus); };
	// One town's guns are laid in a frame and no more: the nearest that wants it.
	int32 LayNow = INDEX_NONE;
	if (CameraDistance < GunsSeenTo)
	{
		double Nearest = 1.2 * CameraDistance + 400.0;
		for (const TPair<int32, TArray<FFlakGun>>& Town : FlakGuns)
		{
			const FFlakStand* Stands = FlakStands.Find(Town.Key);
			if (Town.Value.Num() > 0 && Data.Regions.IsValidIndex(Town.Key) && (!Stands || Stands->bStale || Stands->Owner != Data.Regions[Town.Key].Owner))
			{
				const double Far = FarOf(Town.Value[0]);
				if (Far < Nearest)
				{
					Nearest = Far;
					LayNow = Town.Key;
				}
			}
		}
	}
	for (TPair<int32, TArray<FFlakGun>>& Town : FlakGuns)
	{
		TArray<FFlakGun>& Guns = Town.Value;
		if (Guns.Num() == 0 || !Data.Regions.IsValidIndex(Town.Key))
		{
			continue;
		}
		const double Aside = AsideOf(Guns[0]);
		const FVector Off(0.0, Aside, 0.0);
		const bool bNear = CameraDistance < GunsSeenTo && FarOf(Guns[0]) < 1.5 * CameraDistance + 600.0;
		FFlakStand& Stand = FlakStands.FindOrAdd(Town.Key);
		const FString& Holder = Data.Regions[Town.Key].Owner;
		if (Stand.bStale || Stand.Owner != Holder)
		{
			if (Town.Key != LayNow)
			{
				continue; // (what stands there stays until its turn comes)
			}
			Gone(Stand.Crews);
			Gone(Stand.Guns);
			Gone(Stand.Turning);
			Stand.bStale = false;
			Stand.Owner = Holder;
			Stand.Aside = Aside;
			TArray<FLinearColor> Kit;
			FMiniatureMesh::FigureKit(Holder, &Kit);
			FMiniatureMesh Barrel, Layers, Men, Iron;
			FlakPits::Gun(Barrel, S, FlakPits::Paint(FMiniatureMesh::VehicleColour(Holder)));
			FlakPits::Layers(Layers, S, Kit);
			for (int32 GunNo = 0; GunNo < Guns.Num(); ++GunNo)
			{
				// (as they lie at rest: a raid's own turning is laid by itself, below)
				const FFlakGun& Gun = Guns[GunNo];
				FlakPits::Crew(Men, Gun.Pivot - FVector(0.0, 0.0, FlakPits::Pivot * S), S, Gun.Rest, Kit, FlakPits::SeedOf(Town.Key, GunNo));
				LayPart(Barrel, Gun.Pivot, Bored(Gun.Rest, FlakPits::RestHeight(FlakPits::SeedOf(Town.Key, GunNo))), Iron);
				LayPart(Layers, Gun.Pivot, FlakPits::Out(Gun.Rest, 1.0), Iron);
			}
			auto Lay = [&](const FMiniatureMesh& Model)
			{
				UProceduralMeshComponent* Mesh = UTheaterStillMesh::Make(this, TEXT("FlakGuns"));
				Mesh->SetupAttachment(Root);
				Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Mesh->SetCastShadow(true);
				Mesh->SetCullDistance(static_cast<float>(1.35 * GunsSeenTo));
				Mesh->CreateMeshSection(0, Model.Vertices, Model.Triangles, Model.Normals, TArray<FVector2D>(), Model.Colors, TArray<FProcMeshTangent>(), false);
				Mesh->SetMaterial(0, SceneryMaterial);
				Mesh->SetRelativeLocation(Off);
				Mesh->RegisterComponent();
				return Mesh;
			};
			Stand.Crews = Lay(Men);
			Stand.Guns = Lay(Iron);
			static bool bSaid = false;
			if (!bSaid)
			{
				bSaid = true;
				UE_LOG(LogTheater, Display, TEXT("Flak guns: %s, %d guns of %s, %d triangles of men and %d of guns"), *Data.Regions[Town.Key].Name, Guns.Num(), *Holder, Men.Triangles.Num() / 3, Iron.Triangles.Num() / 3);
			}
		}
		if (Stand.Aside != Aside)
		{
			Stand.Aside = Aside;
			for (UProceduralMeshComponent* Mesh : { Stand.Crews.Get(), Stand.Guns.Get(), Stand.Turning.Get() })
			{
				if (Mesh)
				{
					Mesh->SetRelativeLocation(Off);
				}
			}
		}

		// ---- The raid over the town, and where its guns are laid for it: a little ahead of the leader, where the shells and the bombers will meet. ----
		const FFlight* Over = nullptr;
		for (const FFlight& Flight : Flights)
		{
			if (Flight.Sortie.Region == Town.Key && Flight.Sortie.Flak > 0 && !Flight.At.IsZero() && Flight.Share > LaidFrom && Flight.Share < LaidTo
				&& (!Over || FMath::Abs(Flight.Share - 0.47) < FMath::Abs(Over->Share - 0.47)))
			{
				Over = &Flight;
			}
		}
		if (!Over && !Stand.bAway)
		{
			continue; // (they lie at rest: nothing to do)
		}
		const FVector Mark = Over ? Over->At + Over->Dir * ((Over->True.IsValid() ? 0.8 * Over->True->Wings : 5.0 * UnitScale)) : FVector::ZeroVector;
		bool bAway = false;
		for (int32 GunNo = 0; GunNo < Guns.Num(); ++GunNo)
		{
			FFlakGun& Gun = Guns[GunNo];
			const uint32 Seed = FlakPits::SeedOf(Town.Key, GunNo);
			double Turn = Gun.Rest, Raise = FlakPits::RestHeight(Seed), Fast = RestsAt, High = RestsAt * 0.6;
			if (Over)
			{
				// (their raid in the turn of the world it is flown in, which may be another than the eye's)
				const double Theirs = Span > 0.0 ? FMath::RoundToDouble((Mark.Y - Gun.Pivot.Y) / Span) * Span : 0.0;
				const FVector Way = Mark - (Gun.Pivot + FVector(0.0, Theirs, 0.0));
				// (no two crews lay their gun quite alike)
				Turn = FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)) + 7.0 * (FlakPits::Toss(Seed, 431u) - 0.5);
				Raise = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Way.Z, FMath::Max(Way.Size2D(), 0.01))) + 4.0 * (FlakPits::Toss(Seed, 433u) - 0.5), 14.0, 84.0);
				// (from where the bombers are right overhead a bearing means nothing: it is let go more and more)
				const double Sure = 1.0 - FMath::SmoothStep(68.0, 84.0, Raise);
				Fast = TurnsAt * FMath::Lerp(0.25, 1.0, Sure) * (0.85 + 0.3 * FlakPits::Toss(Seed, 439u));
				High = RaisedAt;
			}
			Gun.Turned = RaidHeldAt >= 0.0 && Over ? Turn : Toward(Gun.Turned, Turn, Fast * Passed);
			Gun.Raised = RaidHeldAt >= 0.0 && Over ? Raise : Gun.Raised + FMath::Clamp(Raise - Gun.Raised, -High * Passed, High * Passed);
			if (FMath::Abs(Toward(Gun.Turned, Turn, 360.0) - Gun.Turned) < 0.2 && FMath::Abs(Gun.Raised - Raise) < 0.2)
			{
				Gun.Turned = Turn;
				Gun.Raised = Raise;
			}
			else
			{
				bAway = true;
			}
			Gun.Bore = Bored(Gun.Turned, Gun.Raised);
			Gun.bLaid = !Over || FVector::DotProduct(Gun.Bore, Bored(Turn, Raise)) > 0.86; // (within thirty degrees)
			Gun.Muzzle = Gun.Pivot + Gun.Bore * (FlakPits::Barrel * S);
		}
		Stand.bAway = bAway || Over;
		if (!Stand.bAway)
		{
			// They lie as they lay before the raid came: the still model again.
			Gone(Stand.Turning);
			if (Stand.Guns)
			{
				Stand.Guns->SetVisibility(true);
			}
			continue;
		}
		if (!bNear || !Stand.Guns)
		{
			continue; // (they turn, for their fire comes from their mouths, and nobody is near enough to see it)
		}
		FMiniatureMesh Barrel, Layers, Iron;
		TArray<FLinearColor> Kit;
		FMiniatureMesh::FigureKit(Holder, &Kit);
		FlakPits::Gun(Barrel, S, FlakPits::Paint(FMiniatureMesh::VehicleColour(Holder)));
		FlakPits::Layers(Layers, S, Kit);
		for (int32 GunNo = 0; GunNo < Guns.Num(); ++GunNo)
		{
			const FFlakGun& Gun = Guns[GunNo];
			const double Thrown = FlakPits::Kick(Now - Gun.Shots[0].At) * S;
			LayPart(Barrel, Gun.Pivot - Gun.Bore * Thrown, Gun.Bore, Iron);
			LayPart(Layers, Gun.Pivot, FlakPits::Out(Gun.Turned, 1.0), Iron);
		}
		if (!Stand.Turning)
		{
			Stand.Turning = NewObject<UProceduralMeshComponent>(this);
			Stand.Turning->SetupAttachment(Root);
			Stand.Turning->bUseAsyncCooking = false;
			Stand.Turning->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Stand.Turning->SetCastShadow(true);
			Stand.Turning->SetCullDistance(static_cast<float>(1.35 * GunsSeenTo));
			Stand.Turning->CreateMeshSection(0, Iron.Vertices, Iron.Triangles, Iron.Normals, TArray<FVector2D>(), Iron.Colors, TArray<FProcMeshTangent>(), false);
			Stand.Turning->SetMaterial(0, SceneryMaterial);
			Stand.Turning->SetRelativeLocation(Off);
			Stand.Turning->RegisterComponent();
			Stand.Guns->SetVisibility(false);
		}
		else
		{
			Stand.Turning->UpdateMeshSection(0, Iron.Vertices, Iron.Normals, TArray<FVector2D>(), Iron.Colors, TArray<FProcMeshTangent>());
		}
	}
}

/*
 * THE GUNS FIRE. While a raid is over a town each of its guns fires in its own time, so that the fire runs round the ring
 * and no two guns ever fire together (FlakPits::SinceShot). (Until 26 December 2026 a shot was a flash some six points
 * wide for a tenth of a second and one thin grey puff, which nobody saw by day.) Now each is a tongue of fire as long as
 * half the barrel with a glow round it, the shell going up, a blast of smoke thrown up the barrel's line that slows, swells
 * and goes off down the wind, and the dust the blast lifts all round the pit. From high up the flash and the smoke are held
 * to a size that can be seen; from the top of the table there is the flash alone.
 */
void ACampaignMapActor::DrawFlakFire(const FRaidBrush& Brush)
{
	THEATER_SPEED_SCOPE(DrawFlakFire);
	const double S = FlakPits::Metre * UnitScale, Long = FlakPits::Barrel * S, Point = 0.00037 * Brush.Distance;
	const double Span = OverSeam() ? Data.WorldWidth * UnitScale : 0.0;
	const bool bClose = Brush.Distance < 5200.0, bTop = Brush.Distance > 9000.0;
	const float ByNight = FMath::Lerp(1.0f, 0.7f, Brush.Moon); // (let down by night, when the eye is wide open)
	static const bool bHeld = FParse::Param(FCommandLine::Get(), TEXT("TheaterFlakFlashHeld")); // (for a still: every flash held)
	const double FlashLasts = bHeld ? 0.6 : FlakPits::FlashLasts;
	const double Sees = Brush.Distance * 1.6 + 2500.0;
	// (a town's guns are drawn firing once, however many raids are over it; across the chart's seam, once in each turn of
	// the world that has a raid over it, where the buildings' twin stands the town's pits)
	TArray<FIntPoint, TInlineAllocator<8>> Drawn;
	for (const FFlight& Flight : Flights)
	{
		TArray<FFlakGun>* Guns = Flight.Sortie.Flak > 0 && !Flight.At.IsZero() ? FlakGuns.Find(Flight.Sortie.Region) : nullptr;
		if (!Guns || Guns->Num() == 0)
		{
			continue;
		}
		const int32 Town = Flight.Sortie.Region;
		// ---- What has been fired since the last picture, and from where. ----
		for (int32 GunNo = 0; GunNo < Guns->Num(); ++GunNo)
		{
			FFlakGun& Gun = (*Guns)[GunNo];
			const double Since = FlakPits::SinceShot(Town, GunNo, Guns->Num(), Brush.Now), Then = Flight.Share - Since / RaidShape::Lasts;
			// (only what has gone off since the last picture: a gun that comes round late waits for its next turn)
			if (Gun.bLaid && Then > FlakPits::FiresFrom && Then < FlakPits::FiresTo && Brush.Now - Since > FlakLooked && Brush.Now - Since > Gun.Shots[0].At + 0.5 * FlakPits::Reload(Town))
			{
				Gun.Shots[2] = Gun.Shots[1];
				Gun.Shots[1] = Gun.Shots[0];
				Gun.Shots[0].At = Brush.Now - Since;
				Gun.Shots[0].Mouth = Gun.Muzzle;
				Gun.Shots[0].Bore = Gun.Bore;
			}
		}
		const int32 Round = Span > 0.0 ? FMath::RoundToInt32((Flight.At.Y - (*Guns)[0].Pivot.Y) / Span) : 0;
		const FVector ToRaid(0.0, Round * Span, 0.0); // (whole worlds along the chart, to the raid's own)
		if (Drawn.Contains(FIntPoint(Town, Round)) || FVector::DistSquared2D((*Guns)[0].Pivot + ToRaid, Brush.Focus) > Sees * Sees)
		{
			continue;
		}
		Drawn.Add(FIntPoint(Town, Round));
		for (int32 GunNo = 0; GunNo < Guns->Num(); ++GunNo)
		{
			const FFlakGun& Gun = (*Guns)[GunNo];
			for (int32 Shot = 2; Shot >= 0; --Shot)
			{
				const FFlakGun::FShot& Fired = Gun.Shots[Shot];
				const double Age = Brush.Now - Fired.At;
				if (Age < 0.0 || Age > FlakPits::SmokeLasts)
				{
					continue;
				}
				const FVector Mouth = Fired.Mouth + ToRaid, Foot = Gun.Pivot + ToRaid - FVector(0.0, 0.0, FlakPits::Pivot * S);
				const uint32 Own = FlakPits::SeedOf(Town, GunNo) * 131u + static_cast<uint32>(FMath::FloorToInt64(Fired.At * 8.0) & 0xffff);
				Brush.NewHeap(Mouth);
				if (bClose && Age < FlakPits::DustLasts)
				{
					// (the blast lifts the earth of the pit: a low ring that runs out and settles)
					const double Out = 1.0 - FMath::Exp(-4.0 * Age);
					const float Thick = static_cast<float>(0.62 * FMath::SmoothStep(0.02, 0.10, Age) * (1.0 - FMath::SmoothStep(0.35, 1.0, Age / FlakPits::DustLasts)));
					for (int32 J = 0; J < 6; ++J)
					{
						const uint32 Its = Own + 17u * J;
						const FVector At = Foot + FlakPits::Out(60.0 * J + 45.0 * FlakPits::Toss(Its, 3u), Long * (0.40 + (0.55 + 0.20 * FlakPits::Toss(Its, 5u)) * Out), Long * (0.08 + 0.14 * Out)) + Brush.Downwind * (0.25 * Long * Age);
						Brush.Lump(At, Long * (0.16 + 0.30 * Out), FLinearColor(0.50f, 0.43f, 0.33f), Thick, 0.35 + 0.5 * Age / FlakPits::DustLasts, Its);
					}
				}
				if (!bTop && Age > 0.02)
				{
					// (the powder's smoke: thrown up the barrel's line, slowing; it swells, pales and is taken by the wind)
					const double Aged = Age / FlakPits::SmokeLasts, Goes = 1.0 - FMath::Exp(-5.5 * Age), Swells = 1.0 - FMath::Exp(-2.4 * Age);
					const double Least = 3.4 * Point * (0.6 + Swells);
					const float Hot = static_cast<float>(1.0 - FMath::SmoothStep(0.05, 0.20, Age));
					const FLinearColor Ink = FMath::Lerp(FLinearColor(0.62f, 0.59f, 0.54f), FLinearColor(1.0f, 0.66f, 0.34f), Hot);
					const int32 Many = bClose ? 4 : 2;
					for (int32 J = Many - 1; J >= 0; --J)
					{
						const uint32 Its = Own + 29u * J + 7u;
						const double Along = (0.18 + (bClose ? 0.42 : 0.7) * J) * Goes, Aside = 0.16 * Swells * (FlakPits::Toss(Its, 11u) - 0.5);
						const FVector At = Mouth + Fired.Bore * (Long * Along) + Brush.Right * (Long * Aside) + Brush.Downwind * (0.42 * Long * Age) + FVector(0.0, 0.0, 0.10 * Long * Age);
						const float Thick = static_cast<float>((0.95 - 0.10 * J) * FMath::SmoothStep(0.02, 0.07, Age) * FMath::Square(1.0 - FMath::SmoothStep(0.25, 1.0, Aged)));
						Brush.Lump(At, FMath::Max(Long * (0.17 + 0.04 * J + (0.46 + 0.09 * J) * Swells), Least), Ink, Thick, 0.10 + 0.75 * Aged, Its);
					}
				}
				if (!bTop && !bHeld && Age < FlakPits::ShellLasts)
				{
					const double Up = Long * (1.0 + 15.0 * Age);
					Brush.Flash(Mouth + Fired.Bore * Up, Fired.Bore, FMath::Max(0.50 * Long, 5.0 * Point), FMath::Max(0.030 * Long, 0.8 * Point), FLinearColor(1.0f, 0.78f, 0.40f), static_cast<float>(0.85 * (1.0 - FMath::SmoothStep(0.10, FlakPits::ShellLasts, Age))) * ByNight);
				}
				if (Age < FlashLasts)
				{
					const float Strong = static_cast<float>(bHeld ? 1.0 : 1.0 - FMath::SmoothStep(0.45, 1.0, Age / FlashLasts)) * ByNight;
					const double Fire = FMath::Max(0.54 * Long, 8.0 * Point) * (0.85 + 0.3 * FlakPits::Toss(Own, 23u)) * (0.8 + 0.35 * FMath::SmoothStep(0.0, 0.05, Age));
					Brush.Light(Mouth + Fired.Bore * (0.5 * Fire), 2.7 * Fire, FLinearColor(1.0f, 0.50f, 0.16f), 0.42f * Strong);
					Brush.Flash(Mouth + Fired.Bore * (0.95 * Fire), Fired.Bore, 1.45 * Fire, 0.50 * Fire, FLinearColor(1.0f, 0.52f, 0.14f), 0.92f * Strong);
					if (bClose)
					{
						const double Lies = FMath::Atan2(FVector::DotProduct(Fired.Bore, Brush.Right), FVector::DotProduct(Fired.Bore, Brush.Up));
						Brush.Tongue(Mouth + Fired.Bore * (0.85 * Fire), 0.55 * Fire, 1.15 * Fire, Lies, 12 + static_cast<int32>(Own % 4u), Strong);
					}
					Brush.Flash(Mouth + Fired.Bore * (0.70 * Fire), Fired.Bore, 0.85 * Fire, 0.27 * Fire, FLinearColor(1.0f, 0.90f, 0.62f), 0.95f * Strong);
					Brush.Light(Mouth + Fired.Bore * (0.20 * Fire), 0.55 * Fire, FLinearColor(1.0f, 0.88f, 0.58f), 0.95f * Strong);
				}
			}
		}
	}
	FlakLooked = Brush.Now;
}
