#include "Campaign/CampaignMapAir.h"

#include "Campaign/ArmyPiece.h"
#include "Campaign/CampaignMapActor.h"
#include "TheaterCommand.h"

#include "Async/Async.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"

#include <atomic>

/*
 * (Release 2, row mapair; Brian, 25 December 2026: "I want it to visually and audio impressive", and the campaign "a
 * very smooth and easy and engaging experience so it doesn't feel slow and repetitive".) The map had music and clicks,
 * and nothing between them. Now the ground the camera looks at is heard, softly: see MapAir.h.
 */

// ---- What lies round the ear ------------------------------------------------------------------------------------

void ACampaignMapActor::HearAround(const FVector& Focus, float CameraDistance, const MapAir::Rules& R, FMapEar& Ear, MapAir::Around& Out) const
{
	const FVector2D Looking = WorldToMap(Focus);
	const double Reach = FMath::Clamp(R.Reach * CameraDistance / FMath::Max(UnitScale, 0.01f), R.ReachLeast, R.ReachMost);
	// (over the chart's seam a place is counted in the turn of the world nearest the eye, as what is drawn there is)
	const auto Away = [this, &Looking](const FVector2D& Place) { return FVector2D::Distance(FVector2D(NearX(Place.X, Looking.X), Place.Y), Looking); };

	// The ground: two of its points a frame, all of them in a fifth of a second (at the first look, all at once).
	const int32 Ask = Ear.Ground[MapAir::Points - 1] == FMapEar::EGround::Unasked ? MapAir::Points : 2;
	for (int32 K = 0; K < Ask; ++K)
	{
		const int32 At = Ear.NextPoint;
		Ear.NextPoint = (At + 1) % MapAir::Points;
		double X = 0.0, Y = 0.0;
		MapAir::PointAt(At, X, Y);
		const FVector2D Place(LaidX(Looking.X + X * Reach), Looking.Y + Y * Reach);
		const int32 Region = Data.FindRegionAt(Place.X, Place.Y);
		Ear.bWet[At] = false;
		if (Region == INDEX_NONE)
		{
			Ear.Ground[At] = GroundAt(Place.X, Place.Y) <= 0.0f ? FMapEar::EGround::Water : FMapEar::EGround::Open;
			continue;
		}
		if (HazeSet.Contains(Region))
		{
			Ear.Ground[At] = FMapEar::EGround::Hidden;
			continue;
		}
		const bool bSnow = SnowLying(Place, WinterHard, SouthWinterHard) >= 0.4f;
		Ear.Ground[At] = bSnow ? FMapEar::EGround::Snow : Data.Regions.IsValidIndex(Region) && Data.Regions[Region].Terrain == TEXT("desert") ? FMapEar::EGround::Sand : FMapEar::EGround::Open;
		// (a closed sky, 2, over snow is a snowfall, and makes no sound)
		const int32* const Sky = SkyOfRegion.Find(Region);
		Ear.bWet[At] = Sky && *Sky == 2 && !bSnow;
	}
	int32 Water = 0, Sand = 0, White = 0, Hidden = 0, Wet = 0;
	for (int32 At = 0; At < MapAir::Points; ++At)
	{
		Water += Ear.Ground[At] == FMapEar::EGround::Water;
		Sand += Ear.Ground[At] == FMapEar::EGround::Sand;
		White += Ear.Ground[At] == FMapEar::EGround::Snow;
		Hidden += Ear.Ground[At] == FMapEar::EGround::Hidden;
		Wet += Ear.bWet[At];
	}

	// What stands on it: one kind a frame.
	switch (Ear.NextLook)
	{
	case 0:
		Ear.Town = Ear.Harbour = 0.0;
		for (const FCampaignRegion& Region : Data.Regions)
		{
			const bool bWorks = Region.Factories > 0 || Region.bCapital;
			if ((!bWorks && !Region.bPort) || HazeSet.Contains(Region.Id))
			{
				continue;
			}
			if (const double Far = Away(Region.Center); bWorks && Far < Reach + 20.0)
			{
				const double Size = (Region.bCapital ? 5.2 : Region.Terrain == TEXT("urban") ? 4.4 : 3.4) * TownSpread(Region.Id);
				Ear.Town = FMath::Max(Ear.Town, MapAir::Near(Far, Size, Reach) * FMath::Min(1.0, 0.6 + 0.1 * Region.Factories));
			}
			if (const FVector2D* const Quay = Region.bPort ? TownQuays.Find(Region.Id) : nullptr)
			{
				Ear.Harbour = FMath::Max(Ear.Harbour, MapAir::Near(Away(*Quay), 3.0, Reach));
			}
		}
		break;
	case 1:
	{
		// (the fires of the fronts lie along the frontiers where armies face each other: the nearest of them, by day too)
		double Nearest = TNumericLimits<double>::Max();
		FVector2D Where = FVector2D::ZeroVector;
		for (const FFrontFire& Fire : FrontFires)
		{
			const FVector2D Place = WorldToMap(Fire.At);
			if (const double Far = Away(Place); Far < Nearest)
			{
				Nearest = Far;
				Where = Place;
			}
		}
		// (guns carry further than anything else on the map)
		const bool bSeen = Nearest < Reach * 2.0 + 10.0 && !HazeSet.Contains(Data.FindRegionAt(LaidX(Where.X), Where.Y));
		Ear.Front = bSeen ? MapAir::Near(Nearest, 5.0, Reach * 1.6) : 0.0;
		break;
	}
	case 2:
		Ear.Camp = 0.0;
		for (const TObjectPtr<AArmyPiece>& Piece : Pieces)
		{
			if (Piece && Piece->IsArmy() && !Piece->IsHidden())
			{
				Ear.Camp = FMath::Max(Ear.Camp, MapAir::Near(Away(WorldToMap(Piece->GetActorLocation())), 3.5, Reach));
			}
		}
		break;
	default:
		Ear.Sky = 0.0;
		for (const TPair<int32, TObjectPtr<AArmyPiece>>& Pair : AirPieces)
		{
			if (Pair.Value && !Pair.Value->IsHidden())
			{
				Ear.Sky = FMath::Max(Ear.Sky, MapAir::Near(Away(WorldToMap(Pair.Value->GetActorLocation())), 4.0, Reach));
			}
		}
		// (On the big map aircraft have no pieces of their own: they stand on their airfields, those he knows of, and
		// are in the air where a raid is flown.)
		for (const FParkedField& Field : ParkedFields)
		{
			Ear.Sky = FMath::Max(Ear.Sky, MapAir::Near(Away(Field.Spot), 4.0, Reach));
		}
		for (const FFlight& Flight : Flights)
		{
			if (Flight.Formation && Flight.Formation->IsVisible())
			{
				Ear.Sky = FMath::Max(Ear.Sky, MapAir::Near(Away(WorldToMap(Flight.At)), 6.0, Reach));
			}
		}
		break;
	}
	Ear.NextLook = (Ear.NextLook + 1) % 4;

	Out.Height = CameraDistance;
	Out.Water = static_cast<double>(Water) / MapAir::Points;
	Out.Sand = static_cast<double>(Sand) / MapAir::Points;
	Out.White = static_cast<double>(White) / MapAir::Points;
	Out.Hidden = static_cast<double>(Hidden) / MapAir::Points;
	Out.Wet = static_cast<double>(Wet) / MapAir::Points;
	Out.Town = Ear.Town;
	Out.Harbour = Ear.Harbour;
	Out.Front = Ear.Front;
	Out.Camp = Ear.Camp;
	Out.Sky = Ear.Sky;
	Out.Train = 0.0;
	for (const FTrain& Train : Trains)
	{
		if (Train.Mesh && Train.Mesh->IsVisible())
		{
			Out.Train = FMath::Max(Out.Train, MapAir::Near(Away(WorldToMap(Train.Mesh->GetComponentLocation())), 2.0, Reach));
		}
	}
}

// ---- The sound --------------------------------------------------------------------------------------------------

struct FCampaignMapAir::FMade
{
	MapAir::Mixer Core;
	BattleSoundtrack::FCost Cost;
	/** When the game last said anything, for the sound thread. */
	std::atomic<double> ToldAt{ 0.0 };
	FString Missing;
	int32 Loops = 0;
	double Took = 0.0;
};

void FCampaignMapAir::Send()
{
	bSent = true;
	FString Text;
	BattleSoundtrack::Read(Text);
	Reading = Async(EAsyncExecution::ThreadPool, [Text]() -> TSharedPtr<FMade, ESPMode::ThreadSafe>
	{
		const double From = FPlatformTime::Seconds();
		TSharedPtr<FMade, ESPMode::ThreadSafe> Out = MakeShared<FMade, ESPMode::ThreadSafe>();
		std::string Why;
		if (!Text.IsEmpty())
		{
			Out->Core.R.Read(TCHAR_TO_UTF8(*Text), Why);
		}
		for (int32 Bed = 0; Bed < MapAir::Beds; ++Bed)
		{
			const FString Name(UTF8_TO_TCHAR(MapAir::BedName[Bed]));
			std::vector<uint8_t> Bytes;
			if (BattleSoundtrack::ReadBytes(Name, Bytes) && Out->Core.SetBed(static_cast<MapAir::Bed>(Bed), std::move(Bytes), Why))
			{
				++Out->Loops;
			}
			else
			{
				Out->Missing += (Out->Missing.IsEmpty() ? TEXT("") : TEXT(", ")) + Name;
			}
		}
		Out->Took = FPlatformTime::Seconds() - From;
		return Out;
	});
}

void FCampaignMapAir::Tick(UObject* WorldContext, const ACampaignMapActor& Map, const FVector& Focus, float Distance, bool bHeard, double Real)
{
	const double Now = FPlatformTime::Seconds();
	if (Now >= AskAt)
	{
		// (OPTIONS flips the word while the game runs; the command line is not read each frame for it)
		AskAt = Now + 1.0;
		bWanted = FParse::Param(FCommandLine::Get(), TEXT("TheaterMapAir"));
	}
	if (bFailed || (!bWanted && !Stream.IsUp()))
	{
		return;
	}
	if (!bWanted)
	{
		Close();
		return;
	}
	if (!bSent)
	{
		if (bHeard)
		{
			Send();
		}
		return;
	}
	if (!Made.IsValid() && Reading.IsValid() && Reading.IsReady())
	{
		Made = Reading.Get();
		Reading = TFuture<TSharedPtr<FMade, ESPMode::ThreadSafe>>();
		if (!Made.IsValid() || Made->Loops == 0)
		{
			bFailed = true;
			Made.Reset();
			UE_LOG(LogTheater, Warning, TEXT("Map background: none of its loops is in Content/Data/Score: the map sounds as before."));
			return;
		}
		UE_LOG(LogTheater, Display, TEXT("Map background: %d of %d loops read in %.0f ms%s%s."), Made->Loops, static_cast<int32>(MapAir::Beds), Made->Took * 1000.0,
			Made->Missing.IsEmpty() ? TEXT("") : TEXT("; not there: "), *Made->Missing);
	}
	if (!Made.IsValid())
	{
		return;
	}

	// (put away after half a minute unheard, so that a battle does not carry an idle voice through it)
	SilentFor = bHeard ? 0.0 : SilentFor + Real;
	if (!bHeard)
	{
		Made->Core.SetLevel(0.0f, 0.8f);
		if (SilentFor > 30.0 && Stream.IsUp())
		{
			Stream.Stop(0.0f);
		}
		return;
	}
	MapAir::Around Around;
	Map.HearAround(Focus, Distance, Made->Core.R, Ear, Around);
	Made->Core.Tell(Around);
	Made->ToldAt.store(Now, std::memory_order_relaxed);
	if (!Stream.IsUp())
	{
		// (from silence, so that it steals in)
		Made->Core.SetLevel(0.0f, 0.0f);
		TSharedPtr<FMade, ESPMode::ThreadSafe> Playing = Made;
		if (!Stream.Play(WorldContext, [Playing](float* Out, int32 Frames)
			{
				const uint64 From = FPlatformTime::Cycles64();
				if (FPlatformTime::Seconds() - Playing->ToldAt.load(std::memory_order_relaxed) > 1.5)
				{
					Playing->Core.SetLevel(0.0f, 0.8f);
				}
				Playing->Core.Render(Out, Frames);
				Playing->Cost.Add(From, Frames);
			}, false))
		{
			bFailed = true;
			return;
		}
	}
	else
	{
		Made->Core.SetLevel(1.0f, 2.0f);
	}

	Lived += Real;
	if (Lived >= LogAt)
	{
		// (in a flight that tests it, "-LogCmds=LogTheater Verbose", often enough for every place looked at)
		LogAt = Lived + (UE_LOG_ACTIVE(LogTheater, Verbose) ? 3.0 : Lived < 300.0 ? 20.0 : 300.0);
		FString Heard;
		for (int32 Bed = 0; Bed < MapAir::Beds; ++Bed)
		{
			if (const float Level = Made->Core.LevelOf(static_cast<MapAir::Bed>(Bed)); Level > 0.005f)
			{
				Heard += FString::Printf(TEXT(" %s %+.0f dB"), UTF8_TO_TCHAR(MapAir::BedName[Bed]), 20.0 * FMath::LogX(10.0, static_cast<double>(Level)));
			}
		}
		UE_LOG(LogTheater, Display, TEXT("Map background from %.0f:%s; %s."), Distance, Heard.IsEmpty() ? TEXT(" silent") : *Heard, *Made->Cost.Say());
	}
}

void FCampaignMapAir::Close()
{
	if (Made.IsValid() && Stream.IsUp())
	{
		UE_LOG(LogTheater, Display, TEXT("Map background: ended: %s."), *Made->Cost.Say());
	}
	Stream.Stop(0.6f);
	Ear = FMapEar();
}
