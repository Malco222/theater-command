#include "Battle/SeaUnderLook.h"

#include "Async/Async.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ShowFlags.h"
#include "TextureResource.h"
#include "TheaterCommand.h"

#include <algorithm>
#include <array>

namespace SeaUnderLookParts
{
	/** What the window leaves out while the ink paints all of the picture, by the engine's own names (one that this engine does
	 * not know is passed over). "Translucency" is the one the picture needs; the others only cost the chip. (The sun and the light
	 * thrown back from things stay: what the engine keeps of them from frame to frame is there when the eye is up again.) */
	static const TCHAR* const Out[] = { TEXT("Translucency"), TEXT("Fog"), TEXT("VolumetricFog"), TEXT("Atmosphere"), TEXT("Cloud"), TEXT("DynamicShadows"),
		TEXT("AmbientOcclusion"), TEXT("ScreenSpaceReflections"), TEXT("LightShafts") };

	static FLinearColor Colour(const SeaUnderFilm::Four& V) { return FLinearColor(V.X, V.Y, V.Z, V.W); }
}

FSeaUnderLook::~FSeaUnderLook()
{
	ComeUp();
}

bool FSeaUnderLook::Begin()
{
	UMaterialInterface* Water = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_SeaUnder.M_SeaUnder"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Water)
	{
		UE_LOG(LogTheater, Warning, TEXT("Sea battle: M_SeaUnder is missing (run Tools/build_content.sh): the view under the water keeps its green haze, and no torpedo is followed there."));
		return false;
	}
	Ink.Reset(UMaterialInstanceDynamic::Create(Water, GetTransientPackage()));
	// (half a second's sums for a hand that has nothing else to do: no battle waits for it)
	Painting = Async(EAsyncExecution::ThreadPool, []()
	{
		FPainted Made;
		SeaUnderFilm::MakeNets(SeaUnderFilm::NetSide, Made.Nets);
		SeaUnderFilm::MakeFuzz(SeaUnderFilm::FuzzSide, Made.Fuzz);
		return Made;
	});
	return Ink.IsValid();
}

UTexture2D* FSeaUnderLook::Picture(const TCHAR* Kind, int32 Side, const std::vector<uint8>& Points)
{
	const int32 First = Side * Side * 4;
	if (static_cast<int32>(Points.size()) < First)
	{
		return nullptr;
	}
	UTexture2D* Made = UTexture2D::CreateTransient(Side, Side, PF_R8G8B8A8, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), FName(Kind)));
	if (!Made || !Made->GetPlatformData())
	{
		return nullptr;
	}
	Made->SRGB = false;
	Made->CompressionSettings = TC_VectorDisplacementmap;
	Made->Filter = TF_Trilinear;
	Made->AddressX = TA_Wrap;
	Made->AddressY = TA_Wrap;
	Made->NeverStream = true;
	FTexturePlatformData* Platform = Made->GetPlatformData();
	std::vector<uint8> Level(Points.begin(), Points.begin() + First), Next;
	int32 Wide = Side;
	for (int32 K = 0; Wide >= 1; ++K, Wide /= 2)
	{
		if (!Platform->Mips.IsValidIndex(K))
		{
			Platform->Mips.Add(new FTexture2DMipMap(Wide, Wide, 1));
		}
		FTexture2DMipMap& Mip = Platform->Mips[K];
		Mip.BulkData.Lock(LOCK_READ_WRITE);
		void* To = Mip.BulkData.Realloc(static_cast<int64>(Wide) * Wide * 4);
		FMemory::Memcpy(To, Level.data(), static_cast<SIZE_T>(Wide) * Wide * 4);
		Mip.BulkData.Unlock();
		if (Wide == 1)
		{
			break;
		}
		// (each point of the next level the mean of four)
		const int32 Half = Wide / 2;
		Next.assign(static_cast<size_t>(Half) * Half * 4, 0);
		for (int32 Y = 0; Y < Half; ++Y)
		{
			for (int32 X = 0; X < Half; ++X)
			{
				for (int32 C = 0; C < 4; ++C)
				{
					const int32 A = (2 * Y * Wide + 2 * X) * 4 + C, B = A + Wide * 4;
					Next[(Y * Half + X) * 4 + C] = static_cast<uint8>((Level[A] + Level[A + 4] + Level[B] + Level[B + 4] + 2) / 4);
				}
			}
		}
		Level.swap(Next);
	}
	Made->UpdateResource();
	return Made;
}

void FSeaUnderLook::TakePictures()
{
	if (!Ink.IsValid() || !Painting.IsValid())
	{
		return;
	}
	const FPainted Made = Painting.Get();
	Painting = TFuture<FPainted>();
	Nets.Reset(Picture(TEXT("SeaUnderNets"), SeaUnderFilm::NetSide, Made.Nets));
	Fuzz.Reset(Picture(TEXT("SeaUnderFuzz"), SeaUnderFilm::FuzzSide, Made.Fuzz));
	// (the clouds of bubbles, a list and no picture: no smaller levels, and never read between its points)
	UTexture2D* List = UTexture2D::CreateTransient(SeaUnderFilm::CloudsMost, SeaUnderFilm::CloudsMost, PF_FloatRGBA, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), FName(TEXT("SeaUnderClouds"))));
	if (List && List->GetPlatformData())
	{
		List->SRGB = false;
		List->CompressionSettings = TC_HDR;
		List->Filter = TF_Nearest;
		List->AddressX = TA_Clamp;
		List->AddressY = TA_Clamp;
		List->NeverStream = true;
		FTexture2DMipMap& Mip = List->GetPlatformData()->Mips[0];
		const int64 Whole = static_cast<int64>(SeaUnderFilm::CloudsMost) * SeaUnderFilm::CloudsMost * sizeof(FFloat16Color);
		Mip.BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memzero(Mip.BulkData.Realloc(Whole), Whole);
		Mip.BulkData.Unlock();
		List->UpdateResource();
	}
	Clouds.Reset(List);
	Ink->SetTextureParameterValue(TEXT("Nets"), Nets.Get());
	Ink->SetTextureParameterValue(TEXT("Fuzz"), Fuzz.Get());
	Ink->SetTextureParameterValue(TEXT("Clouds"), Clouds.Get());
}

void FSeaUnderLook::GoUnder(UWorld* World, FPostProcessSettings& Lens)
{
	TakePictures();
	// The lens: the ink's light is in the film's own measure (a middle gray is 0.18), so the exposure is held at one, whatever
	// the battle's was, by day and by night (the night's dark is the water's own). Then the curve, the colour, the edges and the
	// grain the cloud's pictures were judged with (Tools/sea_under/look.cpp, Film), and nothing of the battle's own grade.
	Lens.bOverride_AutoExposureMethod = true;
	Lens.AutoExposureMethod = AEM_Manual;
	Lens.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Lens.AutoExposureApplyPhysicalCameraExposure = false;
	Lens.bOverride_AutoExposureBias = true;
	Lens.AutoExposureBias = 0.0f;
	const FVector4 One(1.0, 1.0, 1.0, 1.0);
	Lens.bOverride_ColorContrast = true;
	Lens.ColorContrast = FVector4(1.22, 1.22, 1.22, 1.0);
	Lens.bOverride_ColorSaturation = true;
	Lens.ColorSaturation = FVector4(0.86, 0.86, 0.86, 1.0);
	Lens.bOverride_ColorSaturationShadows = true;
	Lens.ColorSaturationShadows = One;
	Lens.bOverride_ColorSaturationMidtones = true;
	Lens.ColorSaturationMidtones = One;
	Lens.bOverride_ColorSaturationHighlights = true;
	Lens.ColorSaturationHighlights = One;
	Lens.bOverride_ColorGain = true;
	Lens.ColorGain = One;
	Lens.bOverride_ColorGamma = true;
	Lens.ColorGamma = One;
	Lens.bOverride_SceneColorTint = true;
	Lens.SceneColorTint = FLinearColor::White;
	Lens.bOverride_WhiteTemp = true;
	Lens.WhiteTemp = 6500.0f;
	Lens.bOverride_VignetteIntensity = true;
	Lens.VignetteIntensity = 0.5f;
	Lens.bOverride_BloomIntensity = true;
	Lens.BloomIntensity = 0.5f;
	Lens.bOverride_FilmGrainIntensity = true;
	Lens.FilmGrainIntensity = 0.15f;
	Lens.AddBlendable(Ink.Get(), 1.0f);
	PutAway(World);
}

void FSeaUnderLook::PutAway(UWorld* World)
{
	UGameViewportClient* Has = World ? World->GetGameViewport() : nullptr;
	if (!Has || PutOut.Num() > 0)
	{
		return;
	}
	Window = Has;
	for (const TCHAR* Name : SeaUnderLookParts::Out)
	{
		const int32 Which = FEngineShowFlags::FindIndexByName(Name);
		if (Which != INDEX_NONE && Has->EngineShowFlags.GetSingleFlag(static_cast<uint32>(Which)))
		{
			Has->EngineShowFlags.SetSingleFlag(static_cast<uint32>(Which), false);
			PutOut.Add(Which);
		}
	}
}

void FSeaUnderLook::ComeUp()
{
	if (UGameViewportClient* Had = Window.Get())
	{
		for (const int32 Which : PutOut)
		{
			Had->EngineShowFlags.SetSingleFlag(static_cast<uint32>(Which), true);
		}
	}
	PutOut.Reset();
	Window.Reset();
}

void FSeaUnderLook::Tell(const SeaUnderFilm::Numbers& Now, const FVector& Facing, double UnitsPerMetre)
{
	using SeaUnderLookParts::Colour;
	UMaterialInstanceDynamic* To = Ink.Get();
	if (!To)
	{
		return;
	}
	To->SetVectorParameterValue(TEXT("Ahead"), FLinearColor(static_cast<float>(Facing.X), static_cast<float>(Facing.Y), static_cast<float>(Facing.Z), static_cast<float>(UnitsPerMetre)));
	To->SetVectorParameterValue(TEXT("Clock"), FLinearColor(static_cast<float>(GFrameCounter % 8), 0.0f, 0.0f, 0.0f));
	To->SetVectorParameterValue(TEXT("Eye"), Colour(Now.Eye));
	To->SetVectorParameterValue(TEXT("Sun"), Colour(Now.Sun));
	To->SetVectorParameterValue(TEXT("Murk"), Colour(Now.Murk));
	To->SetVectorParameterValue(TEXT("Takes"), Colour(Now.Takes));
	To->SetVectorParameterValue(TEXT("Lain"), Colour(Now.Lain));
	// (the names made once: Hull0a to Hull3b, Blow0 to Blow2)
	static const std::array<FName, 8> Hulls = []()
	{
		std::array<FName, 8> Names;
		for (int32 K = 0; K < 8; ++K)
		{
			Names[K] = FName(*(FString::Printf(TEXT("Hull%d"), K / 2) + (K % 2 == 0 ? TEXT("a") : TEXT("b"))));
		}
		return Names;
	}();
	static const std::array<FName, 3> Blows = { FName(*FString::Printf(TEXT("Blow%d"), 0)), FName(*FString::Printf(TEXT("Blow%d"), 1)), FName(*FString::Printf(TEXT("Blow%d"), 2)) };
	for (int32 K = 0; K < 4; ++K)
	{
		To->SetVectorParameterValue(Hulls[2 * K], Colour(Now.HullA[K]));
		To->SetVectorParameterValue(Hulls[2 * K + 1], Colour(Now.HullB[K]));
	}
	for (int32 K = 0; K < 3; ++K)
	{
		To->SetVectorParameterValue(Blows[K], Colour(Now.Blows[K]));
	}
	// The clouds: three rows of the list, in a room of their own that the renderer lets go when it has read it.
	UTexture2D* List = Clouds.Get();
	constexpr int32 Wide = SeaUnderFilm::CloudsMost, Rows = 3;
	if (List && List->GetResource() && Now.Clouds.size() >= static_cast<size_t>(Wide * Rows))
	{
		FFloat16Color* Points = new FFloat16Color[Wide * Rows];
		for (int32 K = 0; K < Wide * Rows; ++K)
		{
			Points[K] = FFloat16Color(Colour(Now.Clouds[K]));
		}
		FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Wide, Rows);
		List->UpdateTextureRegions(0, 1, Region, Wide * sizeof(FFloat16Color), sizeof(FFloat16Color), reinterpret_cast<uint8*>(Points),
			[](uint8* Data, const FUpdateTextureRegion2D* Regions)
			{
				delete[] reinterpret_cast<FFloat16Color*>(Data);
				delete Regions;
			});
	}
}
