#include "Battle/FleetSea.h"

#include "Battle/SeaOil.h"

#include "Async/ParallelFor.h"
#include "Campaign/TheaterStillMesh.h"
#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TextureResource.h"
#include "TheaterCommand.h"


using FleetSea::Number;

namespace FleetSeaParts
{
	/** The sheet's rows and columns: enough that a wave a few points high in the picture is drawn by several of them
	 * (Tools/fleet_sea/look.cpp's pictures are made with the same). "-TheaterSeaWaterRows=", "-TheaterSeaWaterColumns=". */
	static constexpr int32 Rows = 560, Columns = 144;
	/** How far the unused corner points stand that make the sheet's bounds the whole sea (metres). */
	static constexpr double Reach = 400000.0, Tall = 60.0;
	/** How often a wake window is drawn (seconds): the fine one thirty times a second while it is close, and the wider it lies
	 * the less often, for a ship then moves less across the picture between two; the broad one. */
	static constexpr double FineNear = 1.0 / 30.0, FineClose = 335.0, FineFar = 1.0 / 8.0, BroadEvery = 0.33;
	/** The fine window's drawing may keep a hand busy for this share of the time and no more: when one takes long (many ships close
	 * by, a hot machine) the next comes later. */
	static constexpr double FineShare = 0.5, FineSlowest = 0.25;
	/** The waves run no faster than this many times real time, however fast the battle does. */
	static constexpr double MostRate = 2.0;

	/** A picture of the sea's on the chip, Levels of it, each filled from From (none: zeros). */
	static UTexture2D* Picture(const TCHAR* Kind, int32 Side, int32 Levels, EPixelFormat Format, int32 Bytes, const uint8* From, bool bRepeats, bool bSlant)
	{
		UTexture2D* Made = UTexture2D::CreateTransient(Side, Side, Format, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), FName(Kind)));
		if (!Made || !Made->GetPlatformData())
		{
			return nullptr;
		}
		Made->SRGB = false;
		Made->CompressionSettings = Format == PF_FloatRGBA ? TC_HDR : TC_VectorDisplacementmap;
		// (bSlant: the World group's own filter, anisotropic, as CampaignTextures' slanting pictures have it: the sea is looked
		// along)
		Made->Filter = bSlant ? TF_Default : TF_Trilinear;
		if (bSlant)
		{
			Made->LODGroup = TEXTUREGROUP_World;
		}
		Made->AddressX = bRepeats ? TA_Wrap : TA_Clamp;
		Made->AddressY = bRepeats ? TA_Wrap : TA_Clamp;
		Made->NeverStream = true;
		FTexturePlatformData* Platform = Made->GetPlatformData();
		int64 Put = 0;
		for (int32 Level = 0; Level < Levels; ++Level)
		{
			const int32 Wide = Side >> Level;
			const int64 Whole = static_cast<int64>(Wide) * Wide * Bytes;
			if (!Platform->Mips.IsValidIndex(Level))
			{
				Platform->Mips.Add(new FTexture2DMipMap(Wide, Wide, 1));
			}
			FTexture2DMipMap& Mip = Platform->Mips[Level];
			Mip.BulkData.Lock(LOCK_READ_WRITE);
			void* Out = Mip.BulkData.Realloc(Whole);
			if (From)
			{
				FMemory::Memcpy(Out, From + Put, Whole);
			}
			else
			{
				FMemory::Memzero(Out, Whole);
			}
			Mip.BulkData.Unlock();
			Put += Whole;
		}
		Made->UpdateResource();
		return Made;
	}

	/** Every level of a picture sent to the chip from where it lies; Keep holds it there, and Reading says when the renderer has it. */
	static void Send(UTexture2D* To, const uint8* From, int32 Side, int32 Bytes, const FUpdateTextureRegion2D* Regions, int32 Levels, const std::shared_ptr<void>& Keep, std::atomic<int32>& Reading)
	{
		if (!To || !To->GetResource() || !From)
		{
			return;
		}
		int64 Put = 0;
		for (int32 Level = 0; Level < Levels; ++Level)
		{
			const int32 Wide = Side >> Level;
			// (the renderer takes them in turn: once it is done with the last, it is done with all)
			std::atomic<int32>* Last = Level + 1 == Levels ? &Reading : nullptr;
			if (Last)
			{
				Last->fetch_add(1);
			}
			To->UpdateTextureRegions(Level, 1, Regions + Level, static_cast<uint32>(Wide * Bytes), static_cast<uint32>(Bytes), const_cast<uint8*>(From + Put),
				[Keep, Last](uint8*, const FUpdateTextureRegion2D*)
				{
					if (Last)
					{
						Last->fetch_sub(1);
					}
				});
			Put += static_cast<int64>(Wide) * Wide * Bytes;
		}
	}

	static FLinearColor Colour(const float* V) { return FLinearColor(V[0], V[1], V[2], V[3]); }
}

FFleetSeaSheet::FLevels::FLevels(int32 Side, int32 InMany) : Many(FMath::Min(InMany, 12))
{
	for (int32 Level = 0; Level < 12; ++Level)
	{
		const uint32 Wide = static_cast<uint32>(FMath::Max(Side >> Level, 1));
		Of[Level] = FUpdateTextureRegion2D(0, 0, 0, 0, Wide, Wide);
	}
}

void FFleetSeaSheet::FLevels::Take(int32 Side, const int32 (&First)[2], const int32 (&Last)[2])
{
	for (int32 Level = 0; Level < Many; ++Level)
	{
		const int32 X = First[0] >> Level, Y = First[1] >> Level, Most = (Side >> Level) - 1;
		Of[Level] = FUpdateTextureRegion2D(X, Y, X, Y, FMath::Min(Last[0] >> Level, Most) - X + 1, FMath::Min(Last[1] >> Level, Most) - Y + 1);
	}
}

FFleetSeaSheet::~FFleetSeaSheet()
{
	End();
}

bool FFleetSeaSheet::Begin(const FRoom& In)
{
	using namespace FleetSeaParts;
	const double Began = FPlatformTime::Seconds();
	End();
	Room = In;
	if (!Room.Owner || !Room.Root)
	{
		return false;
	}
	UMaterialInterface* Water = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_FleetSea.M_FleetSea"));
	if (!Water)
	{
		UE_LOG(LogTheater, Warning, TEXT("Fleet sea: M_FleetSea is missing (run Tools/build_content.sh once to make it); the battle keeps its old sea."));
		return false;
	}
	Ink.Reset(UMaterialInstanceDynamic::Create(Water, Room.Owner));
	if (!Ink.IsValid())
	{
		return false;
	}

	// The waves, from the wind.
	FleetSwell::Weather Told;
	Told.Wind = FMath::Clamp(Room.Wind, 0.5, 24.0);
	Told.Toward = Room.Toward;
	Told.Seed = Room.Seed;
	Told.Swell = Room.LeastSwell;
	Told.SwellLong = Room.SwellLong;
	Swell.Begin(Told);
	const double Waves = FPlatformTime::Seconds();

	// Its pictures.
	for (int32 B = 0; B < FleetSwell::Bands; ++B)
	{
		FBand& Band = Bands[B];
		Band.Place.Reset(Picture(TEXT("FleetSeaPlace"), FleetSwell::N, FleetSwell::Levels, PF_FloatRGBA, 8, nullptr, true, false));
		Band.Lean.Reset(Picture(TEXT("FleetSeaLean"), FleetSwell::N, FleetSwell::Levels, PF_FloatRGBA, 8, nullptr, true, true));
		for (std::shared_ptr<FMoment>& Moment : Band.Moments)
		{
			Moment = std::make_shared<FMoment>();
		}
		Band.Now = Band.Making = INDEX_NONE;
	}
	{
		// (the foam's lace, with its smaller copies: each the mean of the four it stands for)
		static constexpr int32 LaceSide = 512;
		std::vector<uint8_t> All;
		FleetSwell::MakeLace(LaceSide, All);
		size_t From = 0;
		for (int32 Side = LaceSide; Side > 1; Side /= 2)
		{
			const size_t Next = From + static_cast<size_t>(Side) * Side * 4;
			const int32 Half = Side / 2;
			All.resize(Next + static_cast<size_t>(Half) * Half * 4);
			for (int32 Y = 0; Y < Half; ++Y)
			{
				for (int32 X = 0; X < Half; ++X)
				{
					for (int32 C = 0; C < 4; ++C)
					{
						const auto At = [&](int32 Dx, int32 Dy) { return static_cast<int32>(All[From + (static_cast<size_t>(2 * Y + Dy) * Side + 2 * X + Dx) * 4 + C]); };
						All[Next + (static_cast<size_t>(Y) * Half + X) * 4 + C] = static_cast<uint8_t>((At(0, 0) + At(1, 0) + At(0, 1) + At(1, 1) + 2) / 4);
					}
				}
			}
			From = Next;
		}
		Lace.Reset(Picture(TEXT("FleetSeaLace"), LaceSide, 10, PF_R8G8B8A8, 4, All.data(), true, true));
	}
	FleetSea::Window Wins[2];
	FleetSea::WindowsFor(0.0, 0.0, 50.0, 0.0, -0.1, 0.4, 500.0, Wins);
	for (FPane* Pane : { &Fine, &Broad })
	{
		*Pane = FPane();
		const int32 Side = Wins[Pane == &Broad ? 1 : 0].Side;
		Pane->Hands[0] = std::make_shared<FHand>(Side);
		Pane->Hands[1] = std::make_shared<FHand>(Side);
		const int32 Levels = Pane->Hands[0]->Levels.Many;
		Pane->Marks.Reset(Picture(TEXT("FleetSeaMarks"), Side, Levels, PF_R8G8B8A8, 4, nullptr, false, true));
		Pane->Shapes.Reset(Picture(TEXT("FleetSeaShapes"), Side, Levels, PF_FloatRGBA, 8, nullptr, false, true));
		Pane->Of = std::make_shared<FleetWake::Scene>();
		Pane->Shown = Wins[Pane == &Broad ? 1 : 0];
		Pane->Shown.bOn = false;
		if (!Pane->Marks.IsValid() || !Pane->Shapes.IsValid())
		{
			End();
			return false;
		}
	}
	for (int32 B = 0; B < FleetSwell::Bands; ++B)
	{
		const FBand& Band = Bands[B];
		if (!Band.Place.IsValid() || !Band.Lean.IsValid() || !Lace.IsValid())
		{
			End();
			return false;
		}
		Ink->SetTextureParameterValue(FName(*FString::Printf(TEXT("Place%d"), B)), Band.Place.Get());
		Ink->SetTextureParameterValue(FName(*FString::Printf(TEXT("Lean%d"), B)), Band.Lean.Get());
	}
	Ink->SetTextureParameterValue(TEXT("Lace"), Lace.Get());
	Ink->SetTextureParameterValue(TEXT("Mark0"), Fine.Marks.Get());
	Ink->SetTextureParameterValue(TEXT("Mark1"), Broad.Marks.Get());
	Ink->SetTextureParameterValue(TEXT("Shape0"), Fine.Shapes.Get());
	Ink->SetTextureParameterValue(TEXT("Shape1"), Broad.Shapes.Get());

	// The sheet: each point holds its column and row, whole numbers, which the chip keeps exactly; where it lies is the
	// material's. Four points that no triangle uses stand at the sea's far corners, so that the sheet's bounds are the
	// whole sea and it is never left out of a picture.
	int32 Down = Rows, Across = Columns;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaWaterRows="), Down);
	FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaWaterColumns="), Across);
	Down = FMath::Clamp(Down, 60, 2000);
	Across = FMath::Clamp(Across, 24, 1000);
	{
		UTheaterStillMesh* Made = UTheaterStillMesh::Make(Room.Owner, TEXT("FleetSea"));
		Made->SetupAttachment(Room.Root);
		Made->bUseAsyncCooking = false;
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCastShadow(false);
		Made->RegisterComponent();
		const double U = Room.UnitsPerMetre;
		Made->SetWorldLocationAndRotation(FVector(Room.Middle.Y * U, Room.Middle.X * U, 0.0), FRotator::ZeroRotator);
		const int32 Points = (Down + 1) * (Across + 1);
		TArray<FVector> V;
		TArray<FVector2D> Uv;
		TArray<int32> T;
		V.SetNumZeroed(Points);
		Uv.Reserve(Points + 4);
		T.Reserve(Down * Across * 6);
		for (int32 Row = 0; Row <= Down; ++Row)
		{
			for (int32 Col = 0; Col <= Across; ++Col)
			{
				Uv.Add(FVector2D(Col, Row));
			}
		}
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			V.Add(FVector((Corner & 1) ? Reach : -Reach, (Corner & 2) ? Reach : -Reach, (Corner == 1 || Corner == 2) ? Tall : -Tall) * U);
			Uv.Add(FVector2D::ZeroVector);
		}
		for (int32 Row = 0; Row < Down; ++Row)
		{
			for (int32 Col = 0; Col < Across; ++Col)
			{
				const int32 A = Row * (Across + 1) + Col, B = A + 1, D = A + Across + 1, E = D + 1;
				T.Append({ A, B, E, A, E, D });
			}
		}
		Made->CreateMeshSection(0, V, T, TArray<FVector>(), Uv, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		Made->SetMaterial(0, Ink.Get());
		Sheet = Made;
	}

	// The numbers that hold for the battle.
	FleetSea::Light By;
	By.SkyLow[0] = Room.Sky.R;
	By.SkyLow[1] = Room.Sky.G;
	By.SkyLow[2] = Room.Sky.B;
	By.SkyHigh[0] = Room.SkyOver.X;
	By.SkyHigh[1] = Room.SkyOver.Y;
	By.SkyHigh[2] = Room.SkyOver.Z;
	By.SkyFalls = FMath::Max(Room.SkyFalls, 0.02);
	By.SunFrom = FMath::Atan2(Room.Sun.X, Room.Sun.Y);
	By.SunUp = FMath::Asin(FMath::Clamp(Room.Sun.GetSafeNormal().Z, -1.0, 1.0));
	By.SunShare = Room.SunShare;
	Nums = FleetSea::Numbers();
	FleetSea::NumbersOf(Swell, By, Down, Across, Nums);
	for (int32 K = 0; K < FleetSea::NumberCount; ++K)
	{
		Ink->SetVectorParameterValue(FName(FleetSea::NameOf(static_cast<Number>(K))), Colour(Nums.V[K]));
	}
	Sent = Nums;
	Beat = 0;
	// (each battle begins at its own moment of the sea)
	Keeping = FKeeping();
	if (!FParse::Param(FCommandLine::Get(), TEXT("TheaterSeaWakesWhole"))) // (to compare: every picture drawn whole)
	{
		Keeping.Turns = std::make_unique<FleetWake::Rota>(Wins[0].Side);
	}
	bLaid = false;
	SeaT = static_cast<double>((Room.Seed * 40503ull) % 3600ull) * 0.1;
	LastRealT = -1.0;
	Rate = 1.0;
	Step = 1.0 / 60.0;
	BandTotal = BandLongest = TickTotal = TickLongest = 0.0;
	BandCount = TickCount = 0;
	bOn = true;
	bShown = true;
	UE_LOG(LogTheater, Display, TEXT("Fleet sea: wind %.1f m/s, waves %.2f m from trough to crest, %.1f%% of it white; a sheet of %d by %d; %.0f ms for the waves, %.0f ms in all."),
		Told.Wind, Swell.Significant(), 100.0 * Swell.Cover(), Down, Across, 1000.0 * (Waves - Began), 1000.0 * (FPlatformTime::Seconds() - Began));
	return true;
}

double FFleetSeaSheet::FineEvery() const
{
	using namespace FleetSeaParts;
	return FMath::Max(FMath::Clamp(FineNear * Fine.Shown.Size / FineClose, FineNear, FineFar), FMath::Min(Fine.Took / FineShare, FineSlowest));
}

bool FFleetSeaSheet::WantsScene(double RealNow, bool bCut) const
{
	return bOn && (bCut || !Fine.bEver || !Broad.bEver || (!Fine.bDrawing && RealNow - Fine.BegunAt >= FineEvery()) ||
		(!Broad.bDrawing && RealNow - Broad.BegunAt >= FleetSeaParts::BroadEvery) || Keeping.bDue);
}

void FFleetSeaSheet::BeginBands(double T, double Lead, bool bAll)
{
	++Beat;
	for (int32 B = 0; B < FleetSwell::Bands; ++B)
	{
		// (the long waves, which carry the ships, are made afresh every frame. The chop and the ripples run a hand's breadth between
		// two frames, less than shows: one of them a frame is a quarter less to work out and to send)
		const bool bTurns = !bAll && B >= 2;
		if (bTurns && ((Beat + static_cast<uint32>(B)) & 1u) != 0u)
		{
			continue;
		}
		FBand& Band = Bands[B];
		// (a moment neither shown nor still being read by the renderer; none free is a renderer two frames behind: the band
		// holds still for one)
		int32 Free = INDEX_NONE;
		for (int32 K = 0; K < 4 && Free == INDEX_NONE; ++K)
		{
			if (K != Band.Now && Band.Moments[K]->Reading.load() == 0)
			{
				Free = K;
			}
		}
		if (Free == INDEX_NONE)
		{
			continue;
		}
		Band.Making = Free;
		const double When = T + (bTurns ? 1.5 : 1.0) * Lead;
		// (the foam is kept from the band's last moment, which nothing writes meanwhile)
		Band.Work = UE::Tasks::Launch(TEXT("Fleet sea: a band of waves"), [this, B, When, Into = Band.Moments[Free], Before = Band.Now != INDEX_NONE ? Band.Moments[Band.Now] : std::shared_ptr<FMoment>()]()
		{
			const double Began = FPlatformTime::Seconds();
			Swell.Make(B, When, Before ? &Before->Of : nullptr, Into->Of);
			return 1000.0 * (FPlatformTime::Seconds() - Began);
		});
	}
}

void FFleetSeaSheet::EndBands()
{
	double Took = 0.0;
	bool bAny = false;
	for (FBand& Band : Bands)
	{
		if (Band.Making == INDEX_NONE)
		{
			continue;
		}
		Took += Band.Work.GetResult(); // (waits for it, if it is still at it)
		Band.Work = UE::Tasks::TTask<double>();
		Band.Now = Band.Making;
		Band.Making = INDEX_NONE;
		bAny = true;
		const std::shared_ptr<FMoment>& Moment = Band.Moments[Band.Now];
		FleetSeaParts::Send(Band.Place.Get(), reinterpret_cast<const uint8*>(Moment->Of.Place.data()), FleetSwell::N, 8, Moment->Levels.Of, Moment->Levels.Many, Moment, Moment->Reading);
		FleetSeaParts::Send(Band.Lean.Get(), reinterpret_cast<const uint8*>(Moment->Of.Lean.data()), FleetSwell::N, 8, Moment->Levels.Of, Moment->Levels.Many, Moment, Moment->Reading);
	}
	if (bAny)
	{
		BandTotal += Took;
		BandLongest = FMath::Max(BandLongest, Took);
		++BandCount;
	}
}

void FFleetSeaSheet::BeginPane(FPane& Pane, const FleetSea::Window& Where, double Lead, bool bNow)
{
	const std::shared_ptr<FHand>& Hand = Pane.Hands[1 - Pane.Showing];
	if (Hand->Reading.load() != 0)
	{
		return; // (the renderer has not read it yet: the next frame)
	}
	Pane.Next = Where;
	// (drawn for the middle of the time it will be seen: each ship a little further along her way than when the scene was laid)
	*Pane.Of = Laying;
	FleetWake::Ahead(*Pane.Of, LastBattleT + Lead - Laying.Now);
	FleetWake::Rota::Pair Over;
	if (&Pane == &Fine && Keeping.Turns)
	{
		Over = Keeping.Turns->For(Pane.Of->Now, Where.X, Where.Y, Where.Size);
		Pane.Over += Over.Any() ? 1 : 0;
	}
	Pane.bDrawing = true;
	Pane.AskedAt = FPlatformTime::Seconds();
	// (four hands where the frame waits for it, or where the whole of the fine one is to be drawn; else one, when nothing else is to do)
	const int32 Strips = bNow || (&Pane == &Fine && !Over.Any()) ? 4 : 1;
	Pane.Work = UE::Tasks::Launch(TEXT("Fleet sea: a picture of the wakes"), [Hand, Of = Pane.Of, Where, Over, Strips, bNow]()
	{
		const double Began = FPlatformTime::Seconds();
		FleetWake::Window::Strip Strip[4];
		Hand->Drawn.Begin(Where.X, Where.Y, Where.Size);
		const int32 Side = Hand->Drawn.Side();
		const FleetWake::Parting Shared = Over.Any() ? Over.Shared() : FleetWake::Parting();
		ParallelFor(Strips, [&](int32 K)
		{
			Hand->Drawn.Lay(*Of, Side * K / Strips, Side * (K + 1) / Strips, Strip[K], Over.Any() ? &Shared : nullptr);
			if (Over.Any())
			{
				Hand->Drawn.LayKept(*Over.First, *Over.Second, Over.Share, Strip[K]);
			}
		}, bNow ? EParallelForFlags::None : EParallelForFlags::BackgroundPriority);
		Hand->Drawn.Finish(Strip, Strips);
		return 1000.0 * (FPlatformTime::Seconds() - Began);
	}, bNow ? UE::Tasks::ETaskPriority::Normal : UE::Tasks::ETaskPriority::BackgroundNormal);
}

void FFleetSeaSheet::TickKeeping(const FleetSea::Window& Want, double Real, bool bCut)
{
	FKeeping& K = Keeping;
	if (!K.Turns)
	{
		return;
	}
	if (K.Making && K.Work.IsCompleted())
	{
		const double Took = K.Work.GetResult();
		K.Total += Took;
		K.Longest = FMath::Max(K.Longest, Took);
		++K.Count;
		K.Turns->Done(K.Making);
		K.Making.reset();
		K.Work = UE::Tasks::TTask<double>();
	}
	if (bCut)
	{
		// (the kept ones are of another place. One still being drawn is let go of: it holds all it needs itself)
		K.Turns->Clear();
		K.Making.reset();
		K.Work = UE::Tasks::TTask<double>();
		K.MoveX = K.MoveY = 0.0;
	}
	else if (Real > 1.0e-4)
	{
		K.MoveX = FMath::Lerp(K.MoveX, (Want.X - K.Last.X) / Real, 0.25);
		K.MoveY = FMath::Lerp(K.MoveY, (Want.Y - K.Last.Y) / Real, 0.25);
	}
	K.Last = Want;
	if (!K.Making && bLaid)
	{
		K.Making = K.Turns->Next(LastBattleT, FMath::Min(Rate, 16.0), Want.X, Want.Y, Want.Size, K.MoveX, K.MoveY, Laying);
		if (K.Making)
		{
			K.Work = UE::Tasks::Launch(TEXT("Fleet sea: the wakes astern"), [Job = K.Making]()
			{
				const double Began = FPlatformTime::Seconds();
				Job->Draw();
				return 1000.0 * (FPlatformTime::Seconds() - Began);
			}, UE::Tasks::ETaskPriority::BackgroundNormal);
		}
	}
	K.bDue = !K.Making && K.Turns->Wants(LastBattleT, Want.X, Want.Y, Want.Size);
}

void FFleetSeaSheet::EndPane(FPane& Pane)
{
	if (!Pane.bDrawing)
	{
		return;
	}
	const double Took = Pane.Work.GetResult();
	Pane.Work = UE::Tasks::TTask<double>();
	Pane.bDrawing = false;
	Pane.bEver = true;
	Pane.Total += Took;
	Pane.Longest = FMath::Max(Pane.Longest, Took);
	++Pane.Count;
	Pane.Took = FMath::Lerp(Pane.Took, 0.001 * Took, 0.2);
	Pane.Late = FMath::Lerp(Pane.Late, FMath::Min(FPlatformTime::Seconds() - Pane.AskedAt, 0.25), 0.2);
	Pane.Showing = 1 - Pane.Showing;
	const std::shared_ptr<FHand>& Hand = Pane.Hands[Pane.Showing];
	Pane.Shown = Pane.Next;
	Pane.Shown.X = Hand->Drawn.MiddleX();
	Pane.Shown.Y = Hand->Drawn.MiddleY();
	Pane.Shown.bOn = Hand->Drawn.Any();
	if (Pane.Shown.bOn) // (an empty window is not read: nothing to send)
	{
		// (only the part that is not empty, and what of the last one's part must be wiped)
		const int32 Side = Hand->Drawn.Side();
		int32 First[2], Last[2];
		Hand->Drawn.Part(First, Last);
		int32 Low[2], High[2];
		for (int32 K = 0; K < 2; ++K)
		{
			const bool bWas = Pane.Last[0] >= Pane.First[0];
			Low[K] = bWas ? FMath::Min(First[K], Pane.First[K]) : First[K];
			High[K] = bWas ? FMath::Max(Last[K], Pane.Last[K]) : Last[K];
		}
		for (int32 K = 0; K < 2; ++K)
		{
			Pane.First[K] = First[K];
			Pane.Last[K] = Last[K];
		}
		Hand->Levels.Take(Side, Low, High);
		FleetSeaParts::Send(Pane.Marks.Get(), Hand->Drawn.Marks().data(), Side, 4, Hand->Levels.Of, Hand->Levels.Many, Hand, Hand->Reading);
		FleetSeaParts::Send(Pane.Shapes.Get(), reinterpret_cast<const uint8*>(Hand->Drawn.Shapes().data()), Side, 8, Hand->Levels.Of, Hand->Levels.Many, Hand, Hand->Reading);
	}
}

void FFleetSeaSheet::LayFires(double EyeX, double EyeY)
{
	// The four that show most from here: the bright, the broad and the near.
	TArray<TPair<double, int32>, TInlineAllocator<32>> Order;
	for (int32 K = 0; K < Fires.Num(); ++K)
	{
		const FFire& One = Fires[K];
		if (One.Bright > 0.01)
		{
			Order.Add(TPair<double, int32>(-One.Bright * FMath::Max(FMath::Abs(One.Ax) + FMath::Abs(One.Ay), FMath::Abs(One.Bx) + FMath::Abs(One.By)) * One.High / (400.0 + FMath::Square(One.X - EyeX) + FMath::Square(One.Y - EyeY)), K));
		}
	}
	Order.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	for (int32 K = 0; K < FleetSea::MostFires; ++K)
	{
		FleetSea::NumbersFire(K, K < Order.Num() ? Fires[Order[K].Value] : FFire(), EyeX, EyeY, Nums);
	}
}

void FFleetSeaSheet::Tick(double BattleT, double RealNow, const FEye& Eye, bool bHide)
{
	if (!bOn || !Ink.IsValid() || !Sheet.IsValid())
	{
		return;
	}
	const double Began = FPlatformTime::Seconds();
	// The clocks. The waves run with the battle, but no faster than twice real time: at eight times they would only flicker.
	const double Real = LastRealT < 0.0 ? 0.0 : FMath::Clamp(RealNow - LastRealT, 0.0, 0.25);
	const double Fought = LastRealT < 0.0 ? 0.0 : FMath::Max(BattleT - LastBattleT, 0.0);
	LastRealT = RealNow;
	LastBattleT = BattleT;
	SeaT += FMath::Min(Fought, FleetSeaParts::MostRate * Real);
	if (Real > 1.0e-4)
	{
		Step = FMath::Lerp(Step, Real, 0.2);
		Rate = FMath::Lerp(Rate, FMath::Min(Fought / Real, 16.0), 0.35);
	}
	const bool bWasShown = bShown;
	bShown = !bHide;
	if (bShown != bWasShown)
	{
		Sheet->SetVisibility(bShown);
	}
	if (bHide)
	{
		EndBands();
		EndPane(Fine);
		EndPane(Broad);
		bLaid = false;
		return;
	}
	const bool bCut = Eye.bCut || !bWasShown;

	// The waves: the ones worked out since the last frame shown, the next begun.
	EndBands();
	if (Bands[0].Now == INDEX_NONE)
	{
		BeginBands(SeaT, 0.0, true);
		EndBands();
	}
	BeginBands(SeaT, FMath::Min(Rate, FleetSeaParts::MostRate) * Step, false);

	// The eye, on the board.
	const double U = Room.UnitsPerMetre;
	const double EyeX = Eye.At.Y / U, EyeY = Eye.At.X / U, EyeUp = FMath::Max(Eye.At.Z / U, 0.3);
	const FVector Way = Eye.Facing.Vector();
	const double Facing = FMath::Atan2(Way.X, Way.Y), Pitch = FMath::Asin(FMath::Clamp(Way.Z, -1.0, 1.0));
	const double HalfWide = 0.5 * FMath::DegreesToRadians(FMath::Clamp(Eye.LensDegrees, 1.0, 150.0));
	const double HalfHigh = FMath::Atan(FMath::Tan(HalfWide) * FMath::Clamp(Eye.HighOverWide, 0.2, 3.0));

	// The wakes: a picture done is shown, one that is due begun. A cut waits for both.
	FleetSea::Window Wins[2];
	FleetSea::WindowsFor(EyeX, EyeY, EyeUp, Facing, Pitch, HalfWide, Eye.Subject, Wins);
	TickKeeping(Wins[0], Real, bCut);
	for (FPane* Pane : { &Fine, &Broad })
	{
		const FleetSea::Window& Want = Wins[Pane == &Broad ? 1 : 0];
		const double Every = Pane == &Broad ? FleetSeaParts::BroadEvery : FineEvery();
		if (Pane->bDrawing && (bCut || Pane->Work.IsCompleted()))
		{
			EndPane(*Pane);
		}
		if (Pane->bDrawing)
		{
			continue;
		}
		if (bCut || !Pane->bEver)
		{
			BeginPane(*Pane, Want, 0.0, true);
			EndPane(*Pane);
			Pane->BegunAt = RealNow;
		}
		else if (RealNow - Pane->BegunAt >= Every)
		{
			BeginPane(*Pane, Want, FMath::Min(Rate, 16.0) * (0.5 * Every + Pane->Late), false);
			// (kept to its beat, not a frame later each time)
			Pane->BegunAt = FMath::Max(Pane->BegunAt + Every, RealNow - Every);
		}
	}
	bLaid = false;

	// The numbers of the frame.
	const FleetSwell::Fan Laid = FleetSwell::FanFor(EyeUp, Facing, Pitch, HalfWide, HalfHigh, 1.2 * Swell.Significant());
	Wins[0] = Fine.Shown;
	Wins[1] = Broad.Shown;
	FleetSea::NumbersNow(Swell, Laid, EyeX, EyeY, EyeUp, Wins, Nums);
	FleetSea::NumbersLain(EyeX - Room.Middle.X, EyeY - Room.Middle.Y, SeaOil::Goes * Room.Wind * BattleT, Nums);
	LayFires(EyeX, EyeY);
	FleetSea::NumbersHulls(Hulls.GetData(), Hulls.Num(), EyeX, EyeY, Nums);
	// (each one that is not what the material was last told, whichever they are)
	for (int32 K = 0; K < FleetSea::NumberCount; ++K)
	{
		if (FMemory::Memcmp(Sent.V[K], Nums.V[K], sizeof(Nums.V[K])) != 0)
		{
			Ink->SetVectorParameterValue(FName(FleetSea::NameOf(static_cast<Number>(K))), FleetSeaParts::Colour(Nums.V[K]));
			FMemory::Memcpy(Sent.V[K], Nums.V[K], sizeof(Nums.V[K]));
		}
	}
	// (the point of the still sea under the eye, from the sheet's own middle, in the world's axes and units)
	Ink->SetVectorParameterValue(TEXT("Eye"), FLinearColor(static_cast<float>(Eye.At.X - Room.Middle.Y * U), static_cast<float>(Eye.At.Y - Room.Middle.X * U), 0.0f, static_cast<float>(U)));
	const double Took = 1000.0 * (FPlatformTime::Seconds() - Began);
	TickTotal += Took;
	TickLongest = bCut ? TickLongest : FMath::Max(TickLongest, Took);
	++TickCount;
}

void FFleetSeaSheet::MoveTo(const FVector2D& Middle)
{
	UTheaterStillMesh* Made = Sheet.Get();
	if (!bOn || !Made)
	{
		return;
	}
	Room.Middle = Middle;
	Made->SetWorldLocation(FVector(Middle.Y * Room.UnitsPerMetre, Middle.X * Room.UnitsPerMetre, 0.0));
}

double FFleetSeaSheet::HeightAt(double X, double Y, double Least) const
{
	if (!bOn || Bands[0].Now == INDEX_NONE)
	{
		return 0.0;
	}
	const FleetSwell::Sheet* Frames[FleetSwell::Bands];
	for (int32 B = 0; B < FleetSwell::Bands; ++B)
	{
		Frames[B] = Bands[B].Now != INDEX_NONE ? &Bands[B].Moments[Bands[B].Now]->Of : nullptr;
	}
	double Up = Swell.HeightAt(Frames, X, Y, Least);
	if (Fine.Shown.bOn)
	{
		Up += Fine.Hands[Fine.Showing]->Drawn.UpAt(X, Y);
	}
	return Up;
}

double FFleetSeaSheet::WavesAt(double X, double Y, double Least) const
{
	if (!bOn || Bands[0].Now == INDEX_NONE)
	{
		return 0.0;
	}
	const FleetSwell::Sheet* Frames[FleetSwell::Bands];
	for (int32 B = 0; B < FleetSwell::Bands; ++B)
	{
		Frames[B] = Bands[B].Now != INDEX_NONE ? &Bands[B].Moments[Bands[B].Now]->Of : nullptr;
	}
	return Swell.HeightAt(Frames, X, Y, Least, 2);
}

void FFleetSeaSheet::SayTimes()
{
	if (!bOn || TickCount == 0)
	{
		return;
	}
	auto Mean = [](double Total, int32 Count) { return Count > 0 ? Total / Count : 0.0; };
	UE_LOG(LogTheater, Display, TEXT("Fleet sea: %d frames, on the game's thread %.2f ms each (longest %.1f, cuts apart); beside it the waves %.2f ms (longest %.1f), the wakes near %d times %.1f ms (longest %.1f), %d of them over the wakes astern kept %d times %.1f ms (longest %.1f), far %d times %.1f ms (longest %.1f)."),
		TickCount, Mean(TickTotal, TickCount), TickLongest, Mean(BandTotal, BandCount), BandLongest, Fine.Count, Mean(Fine.Total, Fine.Count), Fine.Longest,
		Fine.Over, Keeping.Count, Mean(Keeping.Total, Keeping.Count), Keeping.Longest, Broad.Count, Mean(Broad.Total, Broad.Count), Broad.Longest);
}

void FFleetSeaSheet::End()
{
	// (whatever is still being worked out is waited for: it writes into this)
	for (FBand& Band : Bands)
	{
		if (Band.Work.IsValid())
		{
			Band.Work.Wait();
		}
		Band = FBand(); // (the renderer keeps what it still reads)
	}
	for (FPane* Pane : { &Fine, &Broad })
	{
		if (Pane->Work.IsValid())
		{
			Pane->Work.Wait();
		}
		*Pane = FPane();
	}
	if (Keeping.Work.IsValid())
	{
		Keeping.Work.Wait();
	}
	Keeping = FKeeping();
	if (UTheaterStillMesh* Made = Sheet.Get())
	{
		Made->DestroyComponent();
	}
	Sheet.Reset();
	Ink.Reset();
	Lace.Reset();
	Fires.Reset();
	bOn = bShown = false;
}
