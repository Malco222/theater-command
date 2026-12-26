#include "Battle/AirBattle.h"

#include "AudioMixerBlueprintLibrary.h"
#include "Async/Async.h"
#include "Battle/AirBands.h"
#include "Battle/AirBattleLand.h"
#include "Battle/AirBattleScreen.h"
#include "Battle/AirBattleState.h"
#include "Battle/AirBattleUnitColours.inl"
#include "Battle/AirBombRacks.h"
#include "Battle/AirBombs.h"
#include "Battle/AirGlass.h"
#include "Battle/AirGround.h"
#include "Battle/AirGroundLight.h"
#include "Battle/AirHand.h"
#include "Battle/AirHull.h"
#include "Battle/AirLight.h"
#include "Battle/AirLand.h"
#include "Battle/AirLandClimate.h"
#include "Battle/AirScrew.h"
#include "Battle/AirSheen.h"
#include "Battle/AirShore.h"
#include "Battle/AirLooks.h"
#include "Battle/AirNearest.h"
#include "Misc/ScopeExit.h"
#include "Battle/AirStage.h"
#include "Battle/AirTurret.h"
#include "Battle/BattleMix.h" // (the mix, and the deep one over it: row "deepsound")
#include "Battle/BattleSoundtrack.h" // (rows "layeredscore" and "battleair")
#include "Battle/LandLive.h"
#include "Battle/ModelText.h"
#include "Battle/SeaSplashRows.h" // (a torpedo's own column of water: which row, which recipe file)
#include "Battle/ShipGuns.h"
#include "Battle/StraightMesh.h" // (tc.Speed.QuickPlanes)
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Campaign/ArmyPiece.h"
#include "Campaign/CampaignBattleLook.h"
#include "Campaign/CampaignEnvironment.h"
#include "Campaign/CampaignGameMode.h"
#include "Campaign/CampaignHUD.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignSession.h"
#include "Campaign/CampaignSounds.h"
#include "Campaign/CampaignTextures.h"
#include "Campaign/CampaignUnitTable.h"
#include "Campaign/OwnMachines.h"
#include "Campaign/FilmCritic.h" // film critic: the development facts (-FilmCritic)
#include "Campaign/TheaterSpeed.h" // (TheaterSpeed::LastWindow: the timing eye's frames)
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/Texture2D.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/Material.h"
#include "RenderingThread.h"
#include "CoreGlobals.h" // (GGameThreadTime: the opening held, WarmTick)
#include "RenderTimer.h" // (GRenderThreadTime, as TheaterSpeed reads it)
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/App.h" // (FApp::IsBenchmarking, FApp::UseFixedTimeStep: a run of fixed steps keeps x1 at real time, RealPaceRead)
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ProceduralMeshComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "AudioDevice.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "StaticMeshAttributes.h"
#include "SubmixEffects/AudioMixerSubmixEffectDynamicsProcessor.h"
#include "TheaterCommand.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "Widgets/Layout/SDPIScaler.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <utility>

/** (1.5.1) The opening held (AAirBattle::WarmUp, WarmTick). */
namespace AirParts
{
	/** How long the opening is held at least and at most (s); the frames in a row that must come quick, and how quick
	 * (ms, the frame and both threads). The stalls it waits out were 600 to 1,200 ms; a flying frame on the Mac 20 to 40. */
	static constexpr double WarmLeast = 0.8;
	static constexpr double WarmMost = 8.0;
	static constexpr int32 WarmQuickWanted = 8;
	static constexpr double WarmQuickMs = 80.0;
	/** The black's easing off as the flyover begins (s). */
	static constexpr double CurtainFade = 0.5;
}

namespace AirParts
{
	/** GS6: the clouds' table (AirSky::Chip, its first Rows rows, four floats a texel) sent to its float picture; the copy
	 * is the renderer's until it has read it. */
	static void SendTable(UTexture2D* Picture, const std::vector<float>& Cells, int32 Rows)
	{
		if (!Picture || !Picture->GetResource() || Rows <= 0)
		{
			return;
		}
		const int32 Wide = Picture->GetSizeX();
		Rows = FMath::Min(Rows, Picture->GetSizeY());
		const size_t Floats = static_cast<size_t>(Wide) * static_cast<size_t>(Rows) * 4;
		if (Cells.size() < Floats)
		{
			return;
		}
		float* Copy = static_cast<float*>(FMemory::Malloc(Floats * sizeof(float)));
		FMemory::Memcpy(Copy, Cells.data(), Floats * sizeof(float));
		FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Wide, Rows);
		Picture->UpdateTextureRegions(0, 1, Region, Wide * 4 * sizeof(float), 4 * sizeof(float), reinterpret_cast<uint8*>(Copy),
			[](uint8* Data, const FUpdateTextureRegion2D* Regions)
			{
				FMemory::Free(Data);
				delete Regions;
			});
	}

	/** GS6: a painter of the clouds' shadows alone, for a sky the chip draws: it owns none of the clouds (its part takes
	 * none), so it lays only their shadows, every one the far room lays, point for point (the cloud test), and turns as
	 * loosely as the far room. */
	static void ShadowsAlone(AirSky::Painter& Shade, double Ink)
	{
		Shade = AirSky::Painter();
		AirSky::Part None;
		None.bAll = false;
		None.bNear = false;
		None.Split = 1e18;
		Shade.SetPart(None);
		Shade.SetRoom(1);
		Shade.SetInk(Ink);
		Shade.SetLoose(0.0005, 0.04);
	}

	/** An aircraft casts its shadow only within ShadowFarM of the eye (AS1 of the production lead's battle-scale plan,
	 * 22 November: past a kilometre its shadow is under a pixel on its own skin and kilometres below it on the ground,
	 * yet every one that moves redraws the shadow maps each frame); one on the ground keeps it out to ShadowGroundM,
	 * for parked aircraft stand on their shadows in the strategy view. A tenth more before one already casting stops.
	 * "-TheaterPlaneShadowM=1500" tries another reach in the air (the ground's scaled with it; 0: none cast). */
	constexpr double ShadowFarM = 1000.0, ShadowGroundM = 3000.0;
	static double ShadowScale()
	{
		static const double Scale = []
		{
			double Metres = ShadowFarM;
			FParse::Value(FCommandLine::Get(), TEXT("TheaterPlaneShadowM="), Metres);
			const double Asked = FMath::Clamp(Metres, 0.0, 100000.0) / ShadowFarM;
			if (Asked != 1.0)
			{
				UE_LOG(LogTheater, Display, TEXT("Air battle: aircraft cast shadows within %.0f m (%.0f m on the ground)."), ShadowFarM * Asked, ShadowGroundM * Asked);
			}
			return Asked;
		}();
		return Scale;
	}

	static FString Wide(const std::string& Text)
	{
		return FString(UTF8_TO_TCHAR(Text.c_str()));
	}

	/** The sheet of real-looking clouds (AIR-SCENE.md item 164; worked out off the Mac by Tools/film_clouds), and whether
	 * the clouds are cut from it: unless -TheaterAirOldClouds asks for the shapes the game paints itself, or it is missing. */
	static FString FilmSheetFile()
	{
		return FPaths::ProjectContentDir() / TEXT("Effects/air-clouds-4x4.png");
	}
	static bool FilmClouds()
	{
		static const bool bFilm = !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldClouds")) && FPaths::FileExists(FilmSheetFile());
		return bFilm;
	}

	/** The sheet of cloud shapes (the picture file read, or AirSky::MakeFragments, some 190 ms of work), with its smaller
	 * copies: made once a run on the painters' threads (Battle/AirBands.h), begun as the first battle opens (Open) and waited for when
	 * its sky is laid, most of it done by then. */
	struct FSheetMaking
	{
		TFuture<void> Done;
		CampaignTextures::FLevels Levels;
		bool bBegun = false;
		bool bFromFile = false;
	};
	/** The picture file's numbers, as they stand in it (they are shares of light, not colours: no change of colour space,
	 * and what lies under clear dots is kept). False, and nothing changed, if it is not a square sheet of whole cells. */
	static bool ReadFilmSheet(TArray<FColor>& Out, int32& OutSide)
	{
		FImage Image;
		if (!FImageUtils::LoadImage(*FilmSheetFile(), Image) || Image.SizeX != Image.SizeY || Image.SizeX < AirSky::FragmentCells * 64 || Image.SizeX > 4096
			|| Image.SizeX % AirSky::FragmentCells != 0)
		{
			return false;
		}
		FImage Pixels;
		Image.CopyTo(Pixels, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		const TArrayView64<FColor> View = Pixels.AsBGRA8();
		Out.Reset();
		Out.Append(View.GetData(), static_cast<int32>(View.Num()));
		OutSide = static_cast<int32>(Pixels.SizeX);
		return true;
	}
	static void MakeSheet(FSheetMaking& Making)
	{
		TArray<FColor> Pixels;
		int32 Side = 0;
		Making.bFromFile = FilmClouds() && ReadFilmSheet(Pixels, Side);
		if (!Making.bFromFile)
		{
			std::vector<uint8_t> Rgba;
			AirSky::MakeFragments(Rgba);
			Side = AirSky::FragmentCells * AirSky::FragmentSize;
			Pixels.SetNumUninitialized(Side * Side);
			for (int32 Index = 0; Index < Side * Side; ++Index)
			{
				const size_t C = static_cast<size_t>(Index) * 4;
				Pixels[Index] = FColor(Rgba[C], Rgba[C + 1], Rgba[C + 2], Rgba[C + 3]);
			}
		}
		// (plain numbers, not colours: twice each is the share of the cloud's light)
		CampaignTextures::MakeLevels(Side, Side, Pixels, false, Making.Levels);
	}
	static FSheetMaking& SheetMaking()
	{
		static FSheetMaking Making;
		return Making;
	}
	static void BeginSheet()
	{
		FSheetMaking& Making = SheetMaking();
		if (!Making.bBegun)
		{
			Making.bBegun = true;
			// (the engine's reader of picture files: a module may be loaded on this thread alone, and used on any)
			(void)FModuleManager::Get().LoadModule(TEXT("ImageWrapper"));
			Making.Done = AirBands::Aside([&Making]() { MakeSheet(Making); });
		}
	}
	static const FSheetMaking& WaitSheet()
	{
		BeginSheet();
		FSheetMaking& Making = SheetMaking();
		if (Making.Done.IsValid())
		{
			Making.Done.Wait();
		}
		return Making;
	}

	/** The painter's four numbers a point (AirSky::Painter::SetSprites) as the mesh's two texture coordinates: the
	 * point's place on the sheet, and how much of the sun is behind the eye and ahead. Count points; any the painter
	 * gave none, at the sheet's corner (no cloud there). */
	static void SheetPlaces(const std::vector<float>& From, TArray<FVector2D>& Places, TArray<FVector2D>& Ways, int32 Count)
	{
		Places.SetNumUninitialized(Count);
		Ways.SetNumUninitialized(Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const size_t At = static_cast<size_t>(Index) * 4;
			if (At + 3 < From.size())
			{
				Places[Index] = FVector2D(From[At], From[At + 1]);
				Ways[Index] = FVector2D(From[At + 2], From[At + 3]);
			}
			else
			{
				Places[Index] = FVector2D::ZeroVector;
				Ways[Index] = FVector2D::ZeroVector;
			}
		}
	}

	/** The effects kit's nation rows (us, gb, de, it, jp, su, agreed with the effects thread 17:34Z) from a
	 * recording's nation (USA, UK, GER, ITA, JAP, SOV): empty for any other, which the kit draws in its default. */
	static FString KitNation(const std::string& Nation)
	{
		std::string Up;
		for (const char Ch : Nation) Up += static_cast<char>(std::toupper(static_cast<unsigned char>(Ch)));
		if (Up == "USA" || Up == "US") return TEXT("us");
		if (Up == "UK" || Up == "GBR" || Up == "GB" || Up == "ENG") return TEXT("gb");
		if (Up == "GER" || Up == "DE") return TEXT("de");
		if (Up == "ITA" || Up == "IT") return TEXT("it");
		if (Up == "JAP" || Up == "JPN" || Up == "JP") return TEXT("jp");
		if (Up == "SOV" || Up == "USSR" || Up == "SU") return TEXT("su");
		return FString();
	}

	static std::string Narrow(const FString& Text)
	{
		const FTCHARToUTF8 Utf8(*Text);
		return std::string(Utf8.Get(), static_cast<size_t>(Utf8.Length()));
	}

	/**
	 * The effects kit's calls that came after unreal a7f7f7a (the effects thread, kit heads d359a18 and 1295edc): made
	 * where the kit has them, so the scene builds on either kit. With the newer kit, an air scene draws its guns, hits
	 * and flames out to 4 km, and a burning aircraft's flame is sized to its span.
	 */
	template <typename TKit>
	static void UseAirDistance(TKit* Kit)
	{
		if constexpr (requires(TKit* K) { K->UseAirDistance(); })
		{
			Kit->UseAirDistance();
		}
	}

	template <typename TKit>
	static void TrailStart(TKit* Kit, double Now, int32 Id, const FVector& At, const FVector& Velocity, const FString& Kind, float SpanMetres)
	{
		if constexpr (requires(TKit* K) { K->TrailStart(0.0, 0, FVector::ZeroVector, FVector::ZeroVector, FString(), 0.0f); })
		{
			Kit->TrailStart(Now, Id, At, Velocity, Kind, SpanMetres);
		}
		else
		{
			Kit->TrailStart(Now, Id, At, Velocity, Kind);
		}
	}

	/** Rounds striking an aircraft, with what they found there (the effects kit's AirHit Part, fe0997e89 on the effects line
	 * d1e18fa5f; Brian, 26 November: more of a film's dramatic detail): Part the Hit's own ("fuel", "oil", "coolant";
	 * "skin" draws the strike as before). With the kit's air_hit.spurt on (battle-fx-air-spurt.json, laid by the row
	 * flyOilFilm) the spray that leaves the hole. No Part (the row off), or an older kit: the call made as it always was. */
	template <typename TKit>
	static void AirHit(TKit* Kit, double Now, const FVector& At, const FVector& Normal, const FVector& Velocity, const FString& Kind, const FString& Part)
	{
		if constexpr (requires(TKit* K) { K->AirHit(0.0, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FString(), FString()); })
		{
			if (!Part.IsEmpty())
			{
				Kit->AirHit(Now, At, Normal, Velocity, Kind, Part);
				return;
			}
		}
		Kit->AirHit(Now, At, Normal, Velocity, Kind);
	}

	/** Contrails (the effects kit's VapourMove and VapourStop, fe0997e89 on the effects line d1e18fa5f; the row flyVapour):
	 * every frame for an aircraft over the day's trail height, its place, velocity, strength (PlaneOut::Vapour), its LIVE
	 * engines' places, the day's cloud cover and its span; VapourStop once when it trails no longer. Made where the kit has
	 * the calls; an older kit draws none. */
	template <typename TKit>
	static void VapourMove(TKit* Kit, double Now, int32 Key, const FVector& At, const FVector& Velocity, float Strength, const TArray<FVector>& Engines, float Cover, float SpanMetres)
	{
		if constexpr (requires(TKit* K) { K->VapourMove(0.0, int32(0), FVector::ZeroVector, FVector::ZeroVector, 0.0f, TArray<FVector>(), 0.0f, 0.0f); })
		{
			Kit->VapourMove(Now, Key, At, Velocity, Strength, Engines, Cover, SpanMetres);
		}
	}

	/** (air/planelooks) A contrail held this far under the day's trail height once it has begun, at this faint strength:
	 * PlaneOut::Vapour is 0 at the height and full 600 m over it, so a bomber at the height blinked its trails on and off. */
	constexpr double VapourHoldM = 150.0;
	constexpr double VapourHeldStrength = 0.05;

	template <typename TKit>
	static void VapourStop(TKit* Kit, int32 Key)
	{
		if constexpr (requires(TKit* K) { K->VapourStop(int32(0)); })
		{
			Kit->VapourStop(Key);
		}
	}

	/** A gun firing, with its aircraft's nation where the kit takes it (the art director's G2, 15:38Z: Allied streams
	 * red-orange, German and Italian pale yellow-white, Japanese near white, Soviet green; the effects thread's call,
	 * the nation last, as KitNation names it: us, gb, de, it, jp, su). An older kit draws its one colour. */
	template <typename TKit>
	static void AirGun(TKit* Kit, double Now, int32 Gun, const FVector& Muzzle, const FVector& Aim, const FVector& Carry, const FString& Kind, float Rate, float Mv, const FString& Nation)
	{
		if constexpr (requires(TKit* K) { K->AirGun(0.0, 0, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FString(), 0.0f, 0.0f, FString()); })
		{
			Kit->AirGun(Now, Gun, Muzzle, Aim, Carry, Kind, Rate, Mv, Nation);
		}
		else
		{
			Kit->AirGun(Now, Gun, Muzzle, Aim, Carry, Kind, Rate, Mv);
		}
	}

	/** Whether the effects kit's recipe (Content/Effects/battle-fx.json) turns on its far forms, game.air_far: a trail
	 * past 1.2 km in fewer, longer pieces (trails_on), a gun past 1.5 km as a dash a burst (guns_on). Read once. */
	static double FarSwitch(const TCHAR* Key)
	{
		static const TSharedPtr<FJsonObject> Far = []
		{
			FString Text;
			TSharedPtr<FJsonObject> Recipe;
			const TSharedPtr<FJsonObject>* Game = nullptr;
			const TSharedPtr<FJsonObject>* Out = nullptr;
			if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Effects/battle-fx.json"))) &&
				FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Recipe) && Recipe.IsValid() &&
				Recipe->TryGetObjectField(TEXT("game"), Game) && (*Game)->TryGetObjectField(TEXT("air_far"), Out))
			{
				return *Out;
			}
			return TSharedPtr<FJsonObject>();
		}();
		double Value = 0.0;
		return Far.IsValid() && Far->TryGetNumberField(Key, Value) ? Value : 0.0;
	}
	static bool FarTrailsOn() { return FarSwitch(TEXT("trails_on")) >= 0.5; }
	static bool FarGunsOn() { return FarSwitch(TEXT("guns_on")) >= 0.5; }

	/** The kit from 1295edc (TrailStart with a span) keeps every flame on a full screen and sheds the farthest smoke
	 * first, so the scene may light 24 trails at once on it; 10 on an older kit (the pre-check, 06:08Z). */
	template <typename TKit>
	static constexpr bool HasTrailSpan(const TKit*)
	{
		return requires(TKit* K) { K->TrailStart(0.0, 0, FVector::ZeroVector, FVector::ZeroVector, FString(), 0.0f); };
	}

	/** A bomb's burst where the flight core lands it (the effects kit's BombStick, 01f2dfc7: inside the kit's draw range
	 * the ordinary burst ShellOfSize lays, beyond it a cheaper far form, cross-fading between, so a far raid's carpets are
	 * seen). One bomb to a call, on the core's own spot at its own landing: Count 1, no length, OverSeconds 0, laid at the
	 * kit's next Tick and its id free the frame after (the effects thread, 07:00Z). An older kit lays the near burst. */
	template <typename TKit>
	static void BombBurst(TKit* Kit, double Now, int32 Id, const FVector& At, const FString& Size, const FString& Ground)
	{
		if constexpr (requires(TKit* K) { K->BombStick(0.0, 0, FVector::ZeroVector, FVector::ZeroVector, 0, FString(), FString(), 0.0f); })
		{
			Kit->BombStick(Now, Id, At, At, 1, Size, Ground, 0.0f);
		}
		else
		{
			Kit->ShellOfSize(At, Size, Ground);
		}
	}

	/** The table's put-away (hook lines for CampaignMapActor in Battle/AIR-SCENE.md): while it is set, every piece stays
	 * off the table whatever the hover asks, and the table is busy, so the hover falls quiet. False where the map has
	 * none yet; the scene then keeps the pieces hidden itself. */
	template <typename TMap>
	static bool PutAway(TMap* Map, bool bAway)
	{
		if constexpr (requires(TMap* M) { M->SetPutAway(true); })
		{
			if (Map)
			{
				Map->SetPutAway(bAway);
				return true;
			}
		}
		return false;
	}

	/** The air battle's haze colour (the fog's inscattering, set by HideTheTable; the haze band takes it too). */
	static const FLinearColor AirHazeInk(0.55f, 0.66f, 0.78f);

	/** The haze's colour over the sea: bluer and a little dimmer than AirHazeInk, so that it reads pale blue and not
	 * white (the art director on the Mac's release 2 Midway 01 and Oahu 02, 19:32Z: the haze there read 220 to 225
	 * with blue over red by 5, and filled the top 40% of the picture; she asks blue over red by 10 to 20, white only at
	 * the horizon, where the haze band stands). Bluer again, 22 November: on 2b177386's frames the horizon read
	 * (215,218,225), "only +10 blue", where pale blue is about (196,212,230); the haze band over the sea takes it too.
	 * Bluer and greener again on a1acb552's frames: at 0.40, 0.53, 0.76 (with the air's dust at 0.6 over the sea) the
	 * horizon read (193,201,212), the art director asking blue +18 and green +10, the fade's span as it is (22 November
	 * 08:13Z); about 145 levels a unit of the ink there, as the last step moved it.
	 * "-TheaterSeaHazeInk=0.42,0.60,0.88" tries another. */
	static FLinearColor SeaHazeInk()
	{
		double R = 0.42, G = 0.60, B = 0.88;
		FString Asked;
		if (FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaHazeInk="), Asked, false))
		{
			TArray<FString> Parts;
			Asked.ParseIntoArray(Parts, TEXT(","), false);
			double* const Into[] = { &R, &G, &B };
			for (int32 K = 0; K < Parts.Num() && K < 3; ++K)
			{
				if (!Parts[K].TrimStartAndEnd().IsEmpty())
				{
					*Into[K] = FMath::Clamp(FCString::Atod(*Parts[K]), 0.0, 4.0);
				}
			}
		}
		return FLinearColor(static_cast<float>(R), static_cast<float>(G), static_cast<float>(B));
	}

	/** The sky behind the fight as the SCREEN shows it (pixel / 255), for the effects kit's SetSky: old flak and aircraft
	 * smoke pales into it as it thins (the effects kit's 2a200875; without it, into a mid grey). Measured on the Mac's
	 * release 2 frames at the fights' heights: over Bremen's deck 219, 224, 230. Over the sea those frames read 220,
	 * 221, 224, a milky haze the art director asked to go pale blue, blue over red by 10 to 20 (SeaHazeInk since r2c),
	 * so the sea's is that: 202, 209, 221. Under a deck the day greys toward 172, 175, 180 by how far under its base the
	 * eye is and how closed it is (Grey, 0 to 1); by night 32, 36, 48, under a deck 22, 23, 26.
	 * "-TheaterSmokeSky=200,208,220" (0 to 255) sets it outright. */
	static FLinearColor SkyBehind(bool bNight, bool bSea, double ToGrey)
	{
		static const FLinearColor Asked = []
		{
			FString Said;
			TArray<FString> Parts;
			if (FParse::Value(FCommandLine::Get(), TEXT("TheaterSmokeSky="), Said, false) && Said.ParseIntoArray(Parts, TEXT(","), false) == 3)
			{
				return FLinearColor(FMath::Clamp(FCString::Atof(*Parts[0]), 0.0f, 255.0f) / 255.0f, FMath::Clamp(FCString::Atof(*Parts[1]), 0.0f, 255.0f) / 255.0f,
					FMath::Clamp(FCString::Atof(*Parts[2]), 0.0f, 255.0f) / 255.0f);
			}
			return FLinearColor(-1.0f, -1.0f, -1.0f);
		}();
		if (Asked.R >= 0.0f)
		{
			return Asked;
		}
		const float Grey = static_cast<float>(FMath::Clamp(ToGrey, 0.0, 1.0));
		const FLinearColor Clear = bNight ? FLinearColor(32.0f / 255.0f, 36.0f / 255.0f, 48.0f / 255.0f)
			: bSea ? FLinearColor(202.0f / 255.0f, 209.0f / 255.0f, 221.0f / 255.0f) : FLinearColor(219.0f / 255.0f, 224.0f / 255.0f, 230.0f / 255.0f);
		const FLinearColor Overcast = bNight ? FLinearColor(22.0f / 255.0f, 23.0f / 255.0f, 26.0f / 255.0f) : FLinearColor(172.0f / 255.0f, 175.0f / 255.0f, 180.0f / 255.0f);
		return FMath::Lerp(Clear, Overcast, Grey);
	}

	/** A haze's colour, by the name this engine gives it. */
	template <typename TFog>
	static FLinearColor HazeColour(const TFog* Fog, const FLinearColor& Else)
	{
		if constexpr (requires(const TFog* F) { FLinearColor(F->FogInscatteringLuminance); })
		{
			return Fog->FogInscatteringLuminance;
		}
		else if constexpr (requires(const TFog* F) { FLinearColor(F->FogInscatteringColor); })
		{
			return Fog->FogInscatteringColor;
		}
		else
		{
			return Else;
		}
	}

	/** The kit's falling debris (kit head 44af184): whether this kit has it. */
	template <typename TKit>
	static constexpr bool HasAirFall(const TKit*)
	{
		return requires(TKit* K) { K->AirFall(0.0, 0, FVector::ZeroVector, FVector::ZeroVector, FString(), 0.0f, 0.0); };
	}

	/** A lost aircraft's debris row: once as it falls (Kind explode, burn or spin; DeckZ the world height where its
	 * pieces leave sight), then every frame of a burning or spinning fall, then when the model is gone. */
	template <typename TKit>
	static void AirFall(TKit* Kit, double Now, int32 Id, const FVector& At, const FVector& Velocity, const FString& Kind, float SpanMetres, double DeckZ)
	{
		if constexpr (requires(TKit* K) { K->AirFall(0.0, 0, FVector::ZeroVector, FVector::ZeroVector, FString(), 0.0f, 0.0); })
		{
			Kit->AirFall(Now, Id, At, Velocity, Kind, SpanMetres, DeckZ);
		}
	}

	/** (Varied shoot-downs, flyFallLooks) The same with the fall's look, 0 to 3, and its bombs aboard, for the kit whose
	 * AirFall takes them (the art director's ruling of 15:02Z 20 November: the explosion's size, hang and fuel streaks by
	 * the look, bigger with the bombs; the ways down, a wing, the tail, a break-up, struck, a collision, each its own);
	 * a kit without them draws Kind as AirFall above. */
	template <typename TKit>
	static void AirFallLook(TKit* Kit, double Now, int32 Id, const FVector& At, const FVector& Velocity, const FString& Kind, float SpanMetres, double DeckZ, int32 Look, bool bBombs)
	{
		if constexpr (requires(TKit* K) { K->AirFall(0.0, 0, FVector::ZeroVector, FVector::ZeroVector, FString(), 0.0f, 0.0, 0, false); })
		{
			Kit->AirFall(Now, Id, At, Velocity, Kind, SpanMetres, DeckZ, Look, bBombs);
		}
		else
		{
			AirFall(Kit, Now, Id, At, Velocity, Kind, SpanMetres, DeckZ);
		}
	}

	template <typename TKit>
	static void AirFallMove(TKit* Kit, double Now, int32 Id, const FVector& At, const FVector& Velocity)
	{
		if constexpr (requires(TKit* K) { K->AirFallMove(0.0, 0, FVector::ZeroVector, FVector::ZeroVector); })
		{
			Kit->AirFallMove(Now, Id, At, Velocity);
		}
	}

	template <typename TKit>
	static void AirFallStop(TKit* Kit, int32 Id)
	{
		if constexpr (requires(TKit* K) { K->AirFallStop(0); })
		{
			Kit->AirFallStop(Id);
		}
	}

	/** The way the campaign hides its own frame while a battle is up (CampaignHUD's ShowFrame, a hook line the 3D
	 * builder adds: see Battle/AIR-SCENE.md). Without it the frame stays under the battle's screen. */
	template <typename THud>
	static void ShowFrame(THud* Hud, bool bShow)
	{
		if constexpr (requires(THud* H) { H->ShowFrame(true); })
		{
			if (Hud)
			{
				Hud->ShowFrame(bShow);
			}
		}
	}

	/** A number from the mix, at a path of fields ("air.flak.soundEvery"), or Default. */
	static double MixNumber(const TSharedPtr<FJsonObject>& Mix, const FString& Path, double Default)
	{
		TArray<FString> Steps;
		Path.ParseIntoArray(Steps, TEXT("."));
		TSharedPtr<FJsonObject> At = Mix;
		for (int32 K = 0; At.IsValid() && K < Steps.Num(); ++K)
		{
			if (K == Steps.Num() - 1)
			{
				double Value = Default;
				return At->TryGetNumberField(Steps[K], Value) ? Value : Default;
			}
			const TSharedPtr<FJsonObject>* Next = nullptr;
			At = At->TryGetObjectField(Steps[K], Next) ? *Next : nullptr;
		}
		return Default;
	}

	/** A true/false from the mix, at a path of fields ("buses.master.limiterAnalogDetector"), or Default. */
	static bool MixFlag(const TSharedPtr<FJsonObject>& Mix, const FString& Path, bool Default)
	{
		TArray<FString> Steps;
		Path.ParseIntoArray(Steps, TEXT("."));
		TSharedPtr<FJsonObject> At = Mix;
		for (int32 K = 0; At.IsValid() && K < Steps.Num(); ++K)
		{
			if (K == Steps.Num() - 1)
			{
				bool Value = Default;
				return At->TryGetBoolField(Steps[K], Value) ? Value : Default;
			}
			const TSharedPtr<FJsonObject>* Next = nullptr;
			At = At->TryGetObjectField(Steps[K], Next) ? *Next : nullptr;
		}
		return Default;
	}

	/** The name of the type an aircraft is drawn as: a nation's plain machine that is a type it had by that type's (the row
	 * ownmachines, AirShow::OwnMachineOf), any other by her own. */
	static std::string DrawnAs(const std::string& Model)
	{
		const std::string Own = AirShow::OwnMachineOf(Model);
		return Own.empty() ? Model : Own;
	}

	/** How many engines an aircraft of this model has (mix.json air.engineLost: its drone drops as they die). */
	static int32 EnginesOf(const std::string& Model, bool bFighter)
	{
		// (as many as the flight core gives the aircraft's shape, AirShow::ShapeOf, so that its dead engines, numbered on
		// that shape, are counted out of the same: a B-24 or an unnamed twin flies on what the shape gives it)
		static std::map<std::pair<std::string, bool>, int32> Known;
		const std::pair<std::string, bool> Which(Model, bFighter);
		auto Found = Known.find(Which);
		if (Found == Known.end())
		{
			Found = Known.emplace(Which, FMath::Max(1, static_cast<int32>(AirShow::ShapeOf(Model, bFighter).Engines.size()))).first;
		}
		return Found->second;
	}

	/** An aircraft's engines still turning, as a share of its drone's energy: 10 log10(left / engines) dB, as a gain. */
	static float LiveEngines(const std::string& Model, bool bFighter, const std::vector<int>& Dead, int32& OutLeft, int32& OutAll)
	{
		OutAll = EnginesOf(Model, bFighter);
		OutLeft = FMath::Max(0, OutAll - static_cast<int32>(Dead.size()));
		return FMath::Sqrt(static_cast<float>(OutLeft) / static_cast<float>(FMath::Max(1, OutAll)));
	}

	static TSharedPtr<FJsonObject> MixObject(const TSharedPtr<FJsonObject>& Mix, const FString& Path)
	{
		TArray<FString> Steps;
		Path.ParseIntoArray(Steps, TEXT("."));
		TSharedPtr<FJsonObject> At = Mix;
		for (const FString& Step : Steps)
		{
			const TSharedPtr<FJsonObject>* Next = nullptr;
			if (!At.IsValid() || !At->TryGetObjectField(Step, Next))
			{
				return nullptr;
			}
			At = *Next;
		}
		return At;
	}

	/** A string, or one of a list of strings (picked by Pick), at a field of an object of the mix. */
	static FString MixTake(const TSharedPtr<FJsonObject>& Object, const FString& Field, int32 Pick = 0)
	{
		if (!Object.IsValid())
		{
			return FString();
		}
		FString One;
		if (Object->TryGetStringField(Field, One))
		{
			return One;
		}
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (Object->TryGetArrayField(Field, List) && List->Num() > 0)
		{
			return (*List)[FMath::Abs(Pick) % List->Num()]->AsString();
		}
		return FString();
	}

	static double Smooth(double Real, double Seconds)
	{
		return 1.0 - FMath::Exp(-Real / FMath::Max(0.01, Seconds));
	}

	/** A cut, told to the renderer: this frame starts afresh, so the last shot's sharpening, light and exposure are not
	 * carried into the new one (the camera and film director's note of 22 November: at each cut the upscaler's history,
	 * the bounced light and the eye's adaptation smeared cloud, flak smoke and light for a frame or a few). */
	static void TellCut(UWorld* Here)
	{
		if (FilmCritic::On()) { FilmCritic::NoteCut(); } // film critic: the frame's camera line says it is a cut
		if (APlayerController* Controller = Here ? Here->GetFirstPlayerController() : nullptr)
		{
			if (Controller->PlayerCameraManager)
			{
				Controller->PlayerCameraManager->SetGameCameraCutThisFrame();
			}
		}
	}

	/** The row "flyHighRaid" (AIR-SCENE.md item 182), read as the battle opens, before its first view is: the raid drawn at
	 * the height such aircraft flew (Battle/AirHeights), as one of its three kinds. Off, every height is the rules' own and
	 * nothing is said. (Development only, no row: "-TheaterAirRaidLevel=high", "mixed" or "ordinary" flies that kind.) */
	static void RaiseHeights(AirFeed::Sky& Board)
	{
		using AirHeights::Level;
		Level Asked = Level::Rules;
		FString Word;
		if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirRaidLevel="), Word))
		{
			Asked = Word == TEXT("high") ? Level::High : Word == TEXT("mixed") ? Level::Mixed : Word == TEXT("ordinary") ? Level::Ordinary : Level::Rules;
		}
		AirFeed::RaiseTo(Board, FLandLive::RuleNow(TEXT("flyHighRaid")), Asked);
		const AirHeights::Raise& High = Board.High;
		if (High.Kind == Level::Rules)
		{
			return;
		}
		if (!High.Is())
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: no high mission (\"Bombers at their real height\", flyHighRaid): drawn at the rules' own heights, and nobody trails."));
			return;
		}
		const TCHAR* Kind = High.Kind == Level::High ? TEXT("a high mission, all of it trails") : High.Kind == Level::Mixed ? TEXT("its high squadrons fly over the rest and trail") : TEXT("an ordinary raid, nobody trails");
		UE_LOG(LogTheater, Display, TEXT("Air battle: the raid is drawn at %.0f m, %s%s (\"Bombers at their real height\", flyHighRaid); trails from %.0f m up; the rules' own band is %.0f m."),
			High.Raid, Kind, Asked != Level::Rules ? TEXT(", as asked with -TheaterAirRaidLevel") : TEXT(""), High.Floor, AirHeights::RaidBand);
	}

	// The paint of the small things: a canopy's silk, an airman, torn skin, a bomb's casing.
	static const FLinearColor Silk(0.93f, 0.92f, 0.88f);
	static const FLinearColor Airman(0.16f, 0.14f, 0.11f);
	static const FLinearColor Skin(0.48f, 0.49f, 0.47f);
	static const FLinearColor Scorched(0.07f, 0.065f, 0.06f);
	static const FLinearColor Casing(0.12f, 0.13f, 0.12f);
}

AAirBattle::AAirBattle()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

namespace
{
	/** A ship's name (else her class) by her key, and whether she is a battleship or a carrier: the guns fire back
	 * picture's ship and its log line. */
	void NoteShip(TMap<int32, FString>& Names, TSet<int32>& Capitals, const AirShow::Ship& Ship)
	{
		if (!Ship.Name.empty() || !Names.Contains(Ship.Id))
		{
			Names.Add(Ship.Id, AirParts::Wide(Ship.Name.empty() ? "a " + Ship.Class : Ship.Name));
		}
		if (Ship.Class == "bb" || Ship.Class == "bc" || Ship.Class == "cv" || Ship.Class == "cvl")
		{
			Capitals.Add(Ship.Id);
		}
	}
}

bool AAirBattle::WantsReplay(FString& OutKey)
{
	return FParse::Value(FCommandLine::Get(), TEXT("TheaterAirBattle="), OutKey) && !OutKey.IsEmpty();
}

// (1.5.1; Brian, 24 November, on the film of a raid flown from the campaign: "why is the plane shaking in the test
// video?") The flight core's smooth flying is on (AirShow::Show::SetSmooth: the roll eased in and out, a formation's
// velocity read over a battle second). "-TheaterAirOldFlying" flies every air battle as 1.5 flew it, for a film of the
// one beside the other.
static bool AirOldFlying()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldFlying"));
	return bAsked;
}

// (release 2: Brian, 26 November 2026 04:11Z, "the bombing video camera is super choppy") The Battle rules card's "The
// raid camera holds steady" (FLandLive's rule "flySteadyEye"; -TheaterAirSteadyEye on, -TheaterAirNoSteadyEye off), read
// once as a battle opens. On, and flying smooth, the strategy camera is AirDesk::Overview's (AimEye); off, as it was.
static bool SteadyEyeOn()
{
	return FLandLive::RuleNow(TEXT("flySteadyEye"));
}

// (release 2: Brian, 25 November 13:27Z, "the bomber is shaking in the video too like the fighter") The Battle rules
// card's "Each bomber keeps her place in her box" (FLandLive's rule "flyBoxKeep"; -TheaterAirBoxKeep on,
// -TheaterAirNoBoxKeep off), read once as a battle opens into AirShow::Show::SetBoxKeep: on, and flying smooth, each
// bomber keeps her slot and her place is eased on to it; off, the bombers fly as they did.
static bool BoxKeepOn()
{
	return FLandLive::RuleNow(TEXT("flyBoxKeep"));
}

// (release 2: Brian, 27 November 2026 01:22:39Z, with a picture of the Bremen raid, "why are all the bombers skattered
// like this? was this normal?") The Battle rules card's "Bombers fly a tight combat box" (FLandLive's rule "flyTightBox";
// -TheaterAirTightBox on, -TheaterAirNoTightBox off), read once as a battle opens into AirShow::Show::SetTightBox: on, a
// day bomber box is laid at the 8th Air Force's own spacing (AirShow::TightSlotOf), and wants "Each bomber keeps her
// place in her box" on with it; off, the box is laid from the rules' width and depth as it was.
static bool TightBoxOn()
{
	return FLandLive::RuleNow(TEXT("flyTightBox"));
}

// (release 2: Brian, 11 December 2026, after a 3D bomber raid on his Play build) Three rows of the Battle rules card,
// each read once as a battle opens into AirShow::Show, looks only (the rules' counts untouched):
// - "The box closes up after a loss" (FLandLive's rule "flyBoxClose"; -TheaterAirBoxClose on, -TheaterAirNoBoxClose
//   off): "when bombers get shot down, the formation should tighten back up to remain that box coverage to protect each
//   other"; SetBoxClose, in the tight box only;
// - "A bomber with an engine out loses her place" ("flyStragFall"; -TheaterAirStragFall, -TheaterAirNoStragFall): "if an
//   engine goes out, they start slowing down and losing their spot in the formation, which makes it easier to be picked
//   off"; SetStragFall;
// - "Escorts fly over their bombers" ("flyEscortOver"; -TheaterAirEscortOver, -TheaterAirNoEscortOver): "The fighters
//   should be flying above the bombers to protect them in a realistic manner, not way out in advance"; SetEscortOver.
// Off, each as before to the byte.
static bool BoxCloseOn()
{
	return FLandLive::RuleNow(TEXT("flyBoxClose"));
}

static bool StragFallOn()
{
	return FLandLive::RuleNow(TEXT("flyStragFall"));
}

static bool EscortOverOn()
{
	return FLandLive::RuleNow(TEXT("flyEscortOver"));
}

// (the three rows in the log as a battle opens, each a line of its own and only when on, for the Mac's check: with all
// three off the log is as it was, line for line)
static void FormationSay(const AirShow::Show& Show)
{
	if (Show.BoxClose())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"The box closes up after a loss\" (flyBoxClose) on%s."),
			Show.TightBox() && Show.Smooth() && Show.BoxKeep() ? TEXT("") : TEXT("; it closes only the tight box (flyTightBox, with flyBoxKeep), which is not flying, so nothing closes"));
	}
	if (Show.StragFall())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"A bomber with an engine out loses her place\" (flyStragFall) on: one kept in her box with an engine out sags %.0f m back and %.0f m down; one falling out of a tight box goes %.0f m clear of its side before she drops."),
			Show.SagBackM, Show.SagDownM, Show.StragClearM);
	}
	if (Show.EscortOver())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Escorts fly over their bombers\" (flyEscortOver) on: escorts made at their stations; a sweep %.0f m over and %.0f m ahead of its box until the enemy's fighters are within %.0f km."),
			Show.SweepOverM, Show.SweepAheadM, Show.SweepOutFrom / 1000.0);
	}
}

// (release 2, pass 2 of 11 December 2026: Brian's Mac pictures, on Bremen's bomb run "two B-17s drawn inside each other")
// The Battle rules card's "Bombers never drawn through one another" (FLandLive's rule "flyBoxApart"; -TheaterAirBoxApart
// on, -TheaterAirNoBoxApart off), read once as a battle opens into AirShow::Show::SetBoxApart: on, a bomber going down is
// no faster than the height she has lost gives and is eased out of the way of those still flying, stragglers are kept
// apart, and a bomber off her place gives way to the others; the tight box's own places are untouched. Looks only: who
// is lost, when and where stay the battle's. Said in the log only when on: off, the log is as it was, line for line.
static bool BoxApartOn()
{
	return FLandLive::RuleNow(TEXT("flyBoxApart"));
}

static void BoxApartRead(AirShow::Show& Show)
{
	Show.SetBoxApart(BoxApartOn());
	if (Show.BoxApart())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Bombers never drawn through one another\" (flyBoxApart) on: a falling bomber eased %.1f m clear of those flying, stragglers %.1f m apart, one off her place giving way %.1f m, skin to skin."),
			Show.ApartM, Show.StragApartM, Show.AsideApartM);
	}
}

// (release 2, 25 December 2026; Brian: "if a plane is spiring out of of formation and going down it can hit and take down
// another plane", "have the other planes aware and try to avoid if possible") The Battle rules card's "Falling planes can hit
// others" (FLandLive's rule "flyCrashes"; -TheaterAirCrashes on, -TheaterAirNoCrashes off), read once as a battle opens: the
// rules say who is struck (AirRulesArgs), and AirShow::Show::SetCrashes has the two touch and the others get out of the way.
// Said in the log only when on: off, the log is as it was, line for line.
static bool CrashesOn()
{
	return FLandLive::RuleNow(TEXT("flyCrashes"));
}

static void CrashesRead(AirShow::Show& Show)
{
	Show.SetCrashes(CrashesOn());
	if (Show.Crashes())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Falling planes can hit others\" (flyCrashes) on: a bomber sees one coming down at her %.1f air seconds ahead and gets %.0f m clear of it."), Show.DodgeLookS, Show.DodgeM);
	}
}

// (release 2, pass 4 of 22 December 2026: Brian, 11 December, "the fire from the machine guns didn't look that real") The
// Battle rules card's "Gunners' fire true to their guns" (FLandLive's rule "flyGunTrue"; -TheaterAirGunTrue on,
// -TheaterAirNoGunTrue off), read once as a battle opens into AirShow::Show::SetGunTrue: on, every bomber's tracers leave
// the gun her file has, and no gunner swings his gun faster than he can lay it. Looks only: who is lost, when and where stay
// the battle's. Said in the log only when on: off, the log is as it was, line for line.
static bool GunTrueOn()
{
	return FLandLive::RuleNow(TEXT("flyGunTrue"));
}

static void GunTrueRead(AirShow::Show& Show)
{
	Show.SetGunTrue(GunTrueOn());
	if (Show.GunTrue())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Gunners' fire true to their guns\" (flyGunTrue) on: each gunner's tracers leave his own gun in his aircraft's file, and a burst that would swing his gun faster than he lays it is held a quarter of a second."));
	}
}

// (release 2, pass 4 of 22 December 2026: Brian, 11 December, "the fighters fly around aimlessly") The Battle rules card's
// "Fighters press their attacks" (FLandLive's rule "flyPressOn"; -TheaterAirPressOn on, -TheaterAirNoPressOn off), read once
// as a battle opens into AirShow::Show::SetPressOn: on, the fighters in a fight fly about the bombers as they are drawn,
// not about the battle's own place for them, kilometres off once a raid has bombed. Looks only: who is lost and when stay
// the battle's. Said in the log only when on: off, the log is as it was, line for line.
static bool PressOnOn()
{
	return FLandLive::RuleNow(TEXT("flyPressOn"));
}

static void PressOnRead(AirShow::Show& Show)
{
	Show.SetPressOn(PressOnOn());
	if (Show.PressesOn())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Fighters press their attacks\" (flyPressOn) on: the fighters in a fight fly about the bombers as they are drawn, through their turn for home."));
	}
}

// (release 2, 26 December 2026, AIR-SCENE.md item 220: Brian, "make it more realistic, and dramatic battles") The Battle rules
// card's "Fighters fire on every pass" (FLandLive's rule "flyPassFire"; -TheaterAirPassFire on, -TheaterAirNoPassFire off),
// read once as a battle opens into AirShow::Show::SetPassFire. Looks only: who is hit, who is lost and when stay the battle's.
// Said in the log only when on: off, the log is as it was, line for line.
static bool PassFireOn()
{
	return FLandLive::RuleNow(TEXT("flyPassFire"));
}

static void PassFireRead(AirShow::Show& Show)
{
	Show.SetPassFire(PassFireOn());
	if (Show.PassFire())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Fighters fire on every pass\" (flyPassFire) on: a pass is flown to its end and fired, and no bomber keeps a mark that hushes the guns about her."));
	}
}

// (release 2, 23 December 2026, AIR-SCENE.md item 122: Brian, "i want it to feel like a movie and realistic with engines
// being show out an bombers being slowed") The Battle rules card's "An engine dies where you can see it" (FLandLive's rule
// "flyEngineOut"; -TheaterAirEngineOut on, -TheaterAirNoEngineOut off), read once as a battle opens into
// AirShow::Show::SetEngineOut: on, a bomber's wing drops toward the engine she loses, she loses way at once, and its
// feathered airscrew runs down to its stop (PlaneOut::DeadTurned, read where the airscrews are turned). Looks only: who
// loses an engine and when stay the battle's. Said in the log only when on: off, the log is as it was, line for line.
static bool EngineOutOn()
{
	return FLandLive::RuleNow(TEXT("flyEngineOut"));
}

static void EngineOutRead(AirShow::Show& Show)
{
	Show.SetEngineOut(EngineOutOn());
	// (AIR-SCENE.md item 175; Brian, 25 December: "once an engine is out an done shouldnt it eventually stop smoking?")
	Show.SetEngineSpent(!FParse::Param(FCommandLine::Get(), TEXT("TheaterAirSmokeForever")));
	UE_LOG(LogTheater, Display, TEXT("Air battle: %s"), Show.EngineSpent()
		? TEXT("a dead engine burns off its oil: its smoke thins to nothing and stops, and an airscrew that windmills seizes (-TheaterAirSmokeForever: neither)")
		: TEXT("a dead engine smokes on for as long as she flies, as before (-TheaterAirSmokeForever)"));
	// (AIR-SCENE.md item 176; Brian, 25 December: "remember parachutes and realistic graphics if they can bail out")
	Show.SetBail(!FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldChutes")), AirShow::Vec(AirSky::Wind.X, AirSky::Wind.Y, 0.0));
	UE_LOG(LogTheater, Display, TEXT("Air battle: %s"), Show.Bail()
		? TEXT("crews who bail out leave by their own hatches and come down under parachutes that stream out and fill (-TheaterAirOldChutes: as before)")
		: TEXT("crews who bail out as before (-TheaterAirOldChutes)"));
	if (Show.EngineOut())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"An engine dies where you can see it\" (flyEngineOut) on: a bomber's wing drops toward the engine she loses, she loses way at once, and its feathered airscrew runs down to its stop."));
	}
}

// (release 2, 24 December 2026, AIR-SCENE.md item 148: over every fleet played, ships blew up 13 to 90 real seconds before
// a dive bomber had let a bomb go) The Battle rules card's "Ships are struck as the bombs land" (FLandLive's rule
// "flyShipStruck"; -TheaterAirShipStruck on, -TheaterAirNoShipStruck off), read once as a battle opens into
// AirShow::Show::SetShipStruck: on, the dive bombers go at the ships the battle has them hit, a bomb that hits comes down on
// her deck and one that misses beside her, and her hit and her end are shown as it lands. Looks only: which ships are hit
// and how they end stay the battle's. Said in the log only when on: off, the log is as it was, line for line.
static bool ShipStruckOn()
{
	return FLandLive::RuleNow(TEXT("flyShipStruck"));
}

static void ShipStruckRead(AirShow::Show& Show)
{
	Show.SetShipStruck(ShipStruckOn());
	if (Show.ShipStruck())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Ships are struck as the bombs land\" (flyShipStruck) on: the dive bombers go at the ships the battle has them hit, and each hit is shown as its bomb comes down."));
	}
}

// (release 2, pass 4 of 22 December 2026, AIR-SCENE.md item 115) The Battle rules card's "Guns and turrets follow their fire"
// (FLandLive's rule "flyGunsTurn"; -TheaterAirGunsTurn on, -TheaterAirNoGunsTurn off), read once as a battle opens: on, the
// show tells which way each gunner has his gun (AirShow::Show::SetGunsTurn), and a near aircraft's turrets and guns are
// drawn turned that way (TurnGuns, Battle/AirTurret). It needs flyGunTrue, whose guns stand where the files have them. Said
// in the log only when on: off, the log is as it was, line for line.
static void GunsTurnRead(FAirBattleState& S)
{
	const bool bAsked = FLandLive::RuleNow(TEXT("flyGunsTurn"));
	S.GunsTurnOn = bAsked && S.Show.GunTrue() ? 1 : 0;
	S.Show.SetGunsTurn(S.GunsTurnOn == 1);
	if (bAsked)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Guns and turrets follow their fire\" (flyGunsTurn) %s"),
			S.GunsTurnOn == 1 ? TEXT("on: a near aircraft's turrets and hand guns turn to the line each gunner has laid, no faster than he lays it, and go back to rest after.")
				: TEXT("asked for, but \"Gunners' fire true to their guns\" (flyGunTrue) is off: every gun stays as modelled."));
	}
}

// (release 2, pass 3 of 15 December 2026: Brian, "when the torpedo or dive bombers are going after a ship have tons of
// anti aircraft gun flak like real like") The Battle rules card's "Ships throw up a wall of anti-aircraft fire" (FLandLive's
// rule "flyShipFlak"; -TheaterAirShipFlak on, -TheaterAirNoShipFlak off), read once as a battle opens into
// AirShow::Show::SetShipFlak (the ships' gunnery shows what the bearing batteries fire while dive and torpedo bombers
// are on their runs, within its bounds) and S.bShipFlak (Open lays battle-fx-air-shipflak.json over both kits: the far
// burst, the far ships' small red tracers). Looks only: the ships' gunnery has its own dice. Said in the log only when on.
static bool ShipFlakOn()
{
	return FLandLive::RuleNow(TEXT("flyShipFlak"));
}

static void ShipFlakRead(FAirBattleState& S)
{
	S.bShipFlak = ShipFlakOn();
	S.Show.SetShipFlak(S.bShipFlak);
	// (the guns round a target on land, AIR-SCENE.md item 169: on the MacBook Air the bomb run over Bremen had not one burst
	// in its sky. They use that row's cheap far bursts. By day only: by night the black smoke is not seen)
	S.Show.SetFlakField(S.bShipFlak && !S.Board.bNight && !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldFlakField")));
	if (S.Show.FlakFieldOn())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: over a target on land the batteries fire salvos and a barrage at the bombers, up to %d bursts hanging (-TheaterAirOldFlakField: as before)."), AirShow::Show::FlakFieldMost);
	}
	if (S.bShipFlak)
	{
		// (development only: -TheaterAirShipFlakMost=24,480,160,80 (the heavy rounds shown a second, the bursts hanging at
		// once, the light streams, the splashes of the splash wall standing); each one given takes the place of the shipped
		// bound, for judging on the Mac how much fire the frame carries. The rounds a second only tell while the bursts
		// hanging allow them: a burst hangs 50 s (WallHangS), so the shipped 650 hanging carry about 11.7 a second and 1,000 would carry 18.)
		FString FlakWallWords;
		if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirShipFlakMost="), FlakWallWords, false))
		{
			double FlakWallAsked[4] = { 0.0, 0.0, 0.0, 0.0 };
			TArray<FString> FlakWallParts;
			FlakWallWords.ParseIntoArray(FlakWallParts, TEXT(","), false);
			for (int32 K = 0; K < FlakWallParts.Num() && K < 4; ++K)
			{
				if (!FlakWallParts[K].TrimStartAndEnd().IsEmpty())
				{
					FlakWallAsked[K] = FCString::Atod(*FlakWallParts[K]);
				}
			}
			S.Show.SetShipWallMost(FlakWallAsked[0], static_cast<int>(FlakWallAsked[1]), static_cast<int>(FlakWallAsked[2]), static_cast<int>(FlakWallAsked[3]));
		}
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Ships throw up a wall of anti-aircraft fire\" (flyShipFlak) on: while dive and torpedo bombers are on their runs, the heavy rounds the batteries fire shown up to %.0f a second and %d bursts hanging (past %.0f m from the eye as heavy_far), %d light streams, %d splashes of the splash wall, %.0f spent rounds a second; battle-fx-air-shipflak.json laid over the kits."),
			S.Show.ShipWallRoundsMost(), S.Show.ShipWallBurstsMost(), S.Show.ShipFlakFarM, S.Show.ShipWallStreamsMost(), S.Show.ShipWallSplashMost(), S.Show.ShipWallPockMost());
	}
}

// (Brian, 11 December 2026, after a raid of the 3D bombers: "I want there to be dramatic explosions and planes being shot
// down", "i never saw flak shoot down a plane or do any damage", "the fire from the machine guns didn't look that real",
// "see the shell casings fall out of the machine guns") The Battle rules card's rows that change only what is shown,
// each read once as a battle opens (-TheaterAir<Name> on, -TheaterAirNo<Name> off):
//  - "Varied shoot-downs" (flyFallLooks): AirShow::Show::SetFallLooks, each fall's debris row by the battle's way down
//    and look, its bombs aboard (the Fall case of PlayEffects);
//  - "Flak that hits" (flyFlakHits): AirShow::Show::SetFlakHits, a loss to flak seen hit by its shell and told so;
//  - "Flak by its size" (flyFlakLook): the kits' battle-fx-air-flak.json, light and medium flak each its own burst,
//    heavy flak's smoke hanging longer;
//  - "Gun smoke trails" (flyGunSmoke): the kits' battle-fx-air-guns.json, each gun's smoke a streak behind it;
//  - "Falling cases" (flyGunCases): the kits' battle-fx-air-cases.json, a fighter's spent cases and links seen falling
//    from her chutes farther off.
static bool FallLooksOn()
{
	return FLandLive::RuleNow(TEXT("flyFallLooks"));
}

static bool FlakHitsOn()
{
	return FLandLive::RuleNow(TEXT("flyFlakHits"));
}

static bool FlakLookOn()
{
	return FLandLive::RuleNow(TEXT("flyFlakLook"));
}

static bool GunSmokeOn()
{
	return FLandLive::RuleNow(TEXT("flyGunSmoke"));
}

static bool GunCasesOn()
{
	return FLandLive::RuleNow(TEXT("flyGunCases"));
}

// (Brian's item 27 again, pass 2: his Bremen still's tracers fat soft salmon dashes, his Pearl Harbor still's ship guns
// two solid beams across the screen) "Tracers as thin sparks" (flyTracerLook): the kits' battle-fx-air-tracers.json,
// short thin tracers with a hot middle, a ship's light AA its own dots without the hose line joining them, and a far
// gun's tracer rounds flying as small sparks instead of a standing dash (game.air_far.guns_spark).
static bool TracerLookOn()
{
	return FLandLive::RuleNow(TEXT("flyTracerLook"));
}

// (those rows, read into the battle's state and its flight core, and in the log as a battle opens; only with one on, so
// that with all off the log is as it was, line for line)
static void ShowRowsRead(FAirBattleState& S)
{
	S.Show.SetFallLooks(FallLooksOn());
	S.Show.SetFlakHits(FlakHitsOn());
	S.bFlakLook = FlakLookOn();
	S.bGunSmoke = GunSmokeOn();
	S.bGunCases = GunCasesOn();
	S.bTracerLook = TracerLookOn();
	if (S.bTracerLook)
	{
		// (its own line, only with it on, so that with it off the log is as it was, line for line)
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Tracers as thin sparks\" (flyTracerLook) on: battle-fx-air-tracers.json laid over the kits."));
	}
	if (!S.Show.FallLooks() && !S.Show.FlakHitsOn() && !S.bFlakLook && !S.bGunSmoke && !S.bGunCases)
	{
		return;
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: \"Varied shoot-downs\" (flyFallLooks) %s; \"Flak that hits\" (flyFlakHits) %s; \"Flak by its size\" (flyFlakLook) %s; \"Gun smoke trails\" (flyGunSmoke) %s; \"Falling cases\" (flyGunCases) %s."),
		S.Show.FallLooks() ? TEXT("on") : TEXT("off"), S.Show.FlakHitsOn() ? TEXT("on") : TEXT("off"), S.bFlakLook ? TEXT("on") : TEXT("off"),
		S.bGunSmoke ? TEXT("on") : TEXT("off"), S.bGunCases ? TEXT("on") : TEXT("off"));
}

// (Release 2, the rules helper's items 19, 21 and 22 of Brian's list of 11 December 2026.) The Battle rules card's five
// air rules rows, which the rules count, not the show: "Fighters fly in their real units" (flyRealUnits; -TheaterAirRealUnits
// on, -TheaterAirNoRealUnits off), "Every battle has its day" (flyDayLuck; -TheaterAirDayLuck, -TheaterAirNoDayLuck) and
// "Aces and veteran crews" (flyAces; -TheaterAirAces, -TheaterAirNoAces); and, since 25 December 2026, "Squadrons take up
// their next task" (flyRejoin; -TheaterAirRejoin, -TheaterAirNoRejoin) and "Falling planes can hit others" (flyCrashes;
// -TheaterAirCrashes, -TheaterAirNoCrashes), which the show has a part in too (CrashesRead). Read once as a battle opens and told to the
// rules before it starts (TC.airRules, src/battle/air/rules.ts): the battle is fought to its end by the rules it opened
// with. A rules bundle without TC.airRules answers an error, which is logged, and the battle opens as before.
static FString AirRulesArgs()
{
	const bool bUnits = FLandLive::RuleNow(TEXT("flyRealUnits"));
	const bool bDay = FLandLive::RuleNow(TEXT("flyDayLuck"));
	const bool bAces = FLandLive::RuleNow(TEXT("flyAces"));
	const bool bRejoin = FLandLive::RuleNow(TEXT("flyRejoin"));
	return FString::Printf(TEXT("[{\"units\":%s,\"day\":%s,\"aces\":%s,\"rejoin\":%s,\"crash\":%s}]"), bUnits ? TEXT("true") : TEXT("false"), bDay ? TEXT("true") : TEXT("false"),
		bAces ? TEXT("true") : TEXT("false"), bRejoin ? TEXT("true") : TEXT("false"), CrashesOn() ? TEXT("true") : TEXT("false"));
}

// (the two rows, in the log as a battle opens: the camera in use and each row's state, for the Mac's check; only with
// either row on, so that with both off the log is as it was, line for line)
static void LogRows(const FAirBattleState& S)
{
	// (the tight combat box's row: a line of its own, only with it on, so that the line below is as it was)
	if (S.Show.TightBox())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Bombers fly a tight combat box\" (flyTightBox) on%s."),
			S.Show.Smooth() && S.Show.BoxKeep() ? TEXT("") : TEXT("; \"Each bomber keeps her place in her box\" (flyBoxKeep) is not flying with it, so a bomber falling out of the box drops back across it"));
	}
	if (!S.bSteadyEye && !S.Show.BoxKeep())
	{
		return;
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: the strategy camera is %s (\"The raid camera holds steady\", flySteadyEye, %s); \"Each bomber keeps her place in her box\" (flyBoxKeep) %s%s."),
		S.Show.Smooth() && S.bSteadyEye ? TEXT("AirDesk::Overview's, held steady, the zoom eased") : TEXT("the old one, the crowd's middle in hard rings"), S.bSteadyEye ? TEXT("on") : TEXT("off"),
		S.Show.BoxKeep() ? TEXT("on") : TEXT("off"), S.Show.Smooth() ? TEXT("") : TEXT("; flying as release 1.5 (-TheaterAirOldFlying), so neither row flies"));
}

// (the fighter pilots, release 2: Brian, 11 December 2026, "the fighters fly around aimlessly", "When a fighter is out of
// ammo, or fuel they should leave the battle and go home", "there should be a notification that they're retreating back
// to refuel") The Battle rules card's three rows for them, each read once as a battle opens: "Fighters attack bombers
// hit and run" (FLandLive's rule "flyHitRun"; -TheaterAirHitRun on, -TheaterAirNoHitRun off) into
// AirShow::Show::SetHitRun; "Fighters with empty guns go home" ("flyGoHome"; -TheaterAirGoHome, -TheaterAirNoGoHome)
// into AirShow::Show::SetGoHome; "Word when fighters turn for home" ("flyHomeWords"; -TheaterAirHomeWords,
// -TheaterAirNoHomeWords) into AirDesk::Desk::SetHomeWords. Off, each as it was.
static void PilotRows(FAirBattleState& S)
{
	S.Show.SetHitRun(FLandLive::RuleNow(TEXT("flyHitRun")));
	S.Show.SetGoHome(FLandLive::RuleNow(TEXT("flyGoHome")));
	S.Desk.SetHomeWords(FLandLive::RuleNow(TEXT("flyHomeWords")));
	// (and the bar between the flags never against "Your chance now" while the bombs are to come: the plainer screen)
	S.Desk.SetChanceBar(AAirBattle::ClearHudOn());
	// (in the log for the Mac's check; only with a row on, so that with all three off the log is as it was, line for line)
	if (!S.Show.HitRun() && !S.Show.GoHome() && !S.Desk.HomeWords())
	{
		return;
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: the fighter pilots' rows: hit and run (flyHitRun) %s, empty guns go home (flyGoHome) %s, word when they turn for home (flyHomeWords) %s."),
		S.Show.HitRun() ? TEXT("on") : TEXT("off"), S.Show.GoHome() ? TEXT("on") : TEXT("off"), S.Desk.HomeWords() ? TEXT("on") : TEXT("off"));
}

// (the raid camera's row on: its part of the log's 5 s sky line, the player's zoom, the eye's distance and the strategy
// camera's jumps of the picture over 20 px since the last; off, nothing, the line as it was)
static FString SteadyEyeSky(FAirBattleState& S, double Distance, double Away)
{
	if (!(S.Show.Smooth() && S.bSteadyEye))
	{
		return FString();
	}
	const FString Part = FString::Printf(TEXT(" The raid camera: the zoom %.0f m, the eye %.0f m off, %d jumps of the picture over 20 px."), Distance, Away, S.OverJumps);
	S.OverJumps = 0;
	return Part;
}

// (release 2: Brian, 27 November 2026 01:17:18Z, "make sure the bomber gunners dont shoot at the other bombers when trying
// to hit a fighter") A bomber's gunner fires no stream whose rounds would pass within a few metres of a bomber of his box
// or an escort, and a kill the battle gave the gunners waits for, or goes to, a window with a clear line
// (AirShow::Show::SetGunLine). The design director ruled it a fault mended (28 November 2026 02:14Z): on for everyone in
// the flight core, with no row of the Battle rules card. Looks only: the battle's count of who falls, when, and every hit
// is the same either way. One line in the log as a battle opens, for the Mac's check.
static void GunLineSay(const AirShow::Show& Show)
{
	if (Show.GunLine())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: gunners hold fire with a friend in the line (a fault mended, on for everyone): no gunner's stream within %.0f m of a friend's wing tips."), Show.GunLineM);
	}
}

// (release 2: Brian, 27 November 2026 01:18:42Z to 01:18:58Z, "how about opening bomb bay doors and dropping bombs?",
// "the lead plane should always be the one to drop first", "then they close the bomb bay doors") The Battle rules card's
// "Bomb bay doors shut once the bay is clear" (FLandLive's rule "flyBombRun"; -TheaterAirBombRun on, -TheaterAirNoBombRun
// off), read once as a battle opens into AirShow::Show::SetBombRun: on, a bomber's doors stay open a moment after her
// last bomb and then shut; off, they shut as it goes, as before. Said in the log only when on: off, the log is as it was.
static bool BombRunOn()
{
	return FLandLive::RuleNow(TEXT("flyBombRun"));
}

static void LogBombRun(const AirShow::Show& Show)
{
	if (Show.BombRun())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Bomb bay doors shut once the bay is clear\" (flyBombRun) on: each bomber's doors held open %.1f air s after her last bomb; the bomber at the head of the box drops first."), Show.StickSteady);
	}
}

// (release 2: the crew radio, 15 December 2026, radio/director) The Battle rules card's "Crew radio chatter" (FLandLive's
// rule "flyCrewRadio"; -TheaterAirCrewRadio on, -TheaterAirNoCrewRadio off), read once as a battle opens: on, the crew of
// the aircraft the eye is with (the one clicked, else the one the close view rides, else the nearest within 150 m) is
// heard on its intercom and radio, one recorded line at a time (Battle/AirRadio's director; the lines are
// Content/Data/Radio/crew-radio.json's, their takes brought in by Tools/build_sounds.py from Sounds/Radio to
// /Game/Campaign/Sounds/Radio). Off, no director is built and nothing is read or loaded: the battle is as it was, to the
// byte. It only listens: nothing the rules count, nor anything drawn, reads it. Said in the log only when on.
static bool CrewRadioOn()
{
	return FLandLive::RuleNow(TEXT("flyCrewRadio"));
}

// The book of the crews' lines, read the first time a battle opens with the row on and kept for the rest of the run
// (every battle speaks from the same book); null, and said once in the log, when it is missing or will not read.
static std::shared_ptr<const AirRadio::Book> RadioBook()
{
	static std::shared_ptr<const AirRadio::Book> Kept;
	static bool bTried = false;
	if (!bTried)
	{
		bTried = true;
		const FString File = FPaths::ProjectContentDir() / TEXT("Data/Radio/crew-radio.json");
		FString Text;
		std::string Error;
		auto Made = std::make_shared<AirRadio::Book>();
		if (!FFileHelper::LoadFileToString(Text, *File))
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: \"Crew radio chatter\" is on but its book %s is missing (is Content/Data/Radio staged with the build?): the crews stay silent"), *File);
		}
		else if (!Made->Read(AirParts::Narrow(Text), Error))
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: \"Crew radio chatter\" is on but its book %s will not read (%s): the crews stay silent"), *File, *AirParts::Wide(Error));
		}
		else
		{
			Kept = Made;
		}
	}
	return Kept;
}

// The director built as the battle opens, before its first view is taken (with the row off, S.Radio stays null).
// Seed: the recording's, so a replay's crews say the same lines at the same moments each time it is played; a live
// battle's from its title and date.
static void RadioRead(FAirBattleState& S, uint64_t Seed)
{
	S.Radio.reset();
	S.bRadioSun = false;
	if (!CrewRadioOn())
	{
		return;
	}
	const std::shared_ptr<const AirRadio::Book> Book = RadioBook();
	if (!Book)
	{
		return;
	}
	if (Seed == 0)
	{
		Seed = 1469598103934665603ull; // (FNV-1a over the battle's title and date)
		for (const char C : S.Board.Title + "|" + S.Board.Date)
		{
			Seed = (Seed ^ static_cast<unsigned char>(C)) * 1099511628211ull;
		}
	}
	S.Radio = std::make_unique<AirRadio::Director>(Book, Seed);
	S.Radio->SetBoard(S.Board.TargetX, S.Board.TargetY, S.Board.TargetR);
	UE_LOG(LogTheater, Display, TEXT("Air battle: \"Crew radio chatter\" (flyCrewRadio) on: %d lines in %d packs; the crew of the aircraft clicked, ridden or within %.0f m is heard (full and silent by mix.json air.radio)."),
		static_cast<int32>(Book->LineCount()), static_cast<int32>(Book->Packs.size()), S.Radio->PickM);
}

// (release 2: Brian, 11 December 2026, of his Play build: "When the bombers were over their target, I never saw them
// open the bomb bay doors or drop their bombs", "it would be fun to be able to see the bombs hitting the ground as well
// too as they pass", and "When the bombers are flying on a raid, it should have a countdown how long until they're over
// their target and dropping their bombs") Three rows of the Battle rules card, each read once as a battle opens, each
// usable without the others, never sent to the land rules (their "fly" keys), said in the log only when on:
// "The camera watches the bomb run" (flyBombEye; -TheaterAirBombEye / -TheaterAirNoBombEye): AirDesk::BombEye, the
// strategy camera taken once a battle to the first box's run and its bombs' fall (Tick, AimEye's BombEyeAim, Draw's
// ridden bomber); "A break in the clouds over the target" (flyBombBreak; -TheaterAirBombBreak / -TheaterAirNoBombBreak):
// a deck keeps the ships' hole over a level raid's target on land (AirSky::Placing::bBreak, AirFeed::BreakOver);
// "Countdown to the target" (flyRaidClock; -TheaterAirRaidClock / -TheaterAirNoRaidClock): AirDesk::RaidClock's line
// under the clock's tag (SAirBattleScreen). Off, each is as before, to the byte.
static bool BombEyeOn()
{
	return FLandLive::RuleNow(TEXT("flyBombEye"));
}

static bool BombBreakOn()
{
	return FLandLive::RuleNow(TEXT("flyBombBreak"));
}

static bool RaidClockOn()
{
	return FLandLive::RuleNow(TEXT("flyRaidClock"));
}

// (the bombs ridden down, AIR-SCENE.md item 163: the fall as a shot close beside the lead's own stick, low over the town
// as it strikes, and on while it burns; "-TheaterAirOldBombFall": the fall from where it began, 4 km up, as before)
static void RideRead(FAirBattleState& S)
{
	const bool bRide = S.bBombEye && !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldBombFall"));
	S.BombEye.SetRide(bRide);
	S.BombEye.SetFar(S.Board.High.FallsLonger()); // (the row "flyHighRaid": a longer fall, watched as long; off, 1)
	// (and the run before it from the side that shows the most of her box behind her, AIR-SCENE.md item 169)
	S.BombEye.SetCrowd(S.bBombEye && !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldBombRun")));
	S.BombEye.Seen = [&S](const AirShow::Vec& From, const AirShow::Vec& To) { return S.SeenPast(From, To); }; // (no deck between them)
	if (S.BombEye.CrowdOn())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the bomb run is filmed with the lead's box behind her (-TheaterAirOldBombRun: as before)."));
	}
	if (bRide)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the bombs are ridden down, and the eye stays while the target burns (-TheaterAirOldBombFall: as before)."));
	}
}

static void LogBombSight(const FAirBattleState& S, bool bClock)
{
	if (S.bBombEye)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"The camera watches the bomb run\" (flyBombEye) on: once a battle, the first box's doors, its lead's stick and its bombs' fall."));
	}
	if (S.SkyPlace.bBreak)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"A break in the clouds over the target\" (flyBombBreak) on: a deck keeps a hole over the target."));
	}
	if (bClock)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"Countdown to the target\" (flyRaidClock) on."));
	}
}

void AAirBattle::ReplayWhenReady(const FString& Key)
{
	PendingReplay = Key;
	SetActorTickEnabled(true);
}

bool AAirBattle::BeginReplay(const FString& Key)
{
	FParse::Value(FCommandLine::Get(), TEXT("TheaterAirBattleShots="), ShotFolder);
	// (the builder's film of a picture run: "-TheaterAirBattleRideHold=40" stays on each ride 40 s after its picture)
	float Hold = 0.5f;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterAirBattleRideHold="), Hold);
	RideHold = FMath::Clamp(static_cast<double>(Hold), 0.5, 300.0);
	// (release 2, the crew radio's listening run: "-TheaterAirRadioListenFrom=600 -TheaterAirRadioListenTill=830
	// -TheaterAirRadioListenDir=<folder>", air seconds)
	float ListenAirFrom = -1.0f, ListenAirTill = -1.0f;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterAirRadioListenFrom="), ListenAirFrom);
	FParse::Value(FCommandLine::Get(), TEXT("TheaterAirRadioListenTill="), ListenAirTill);
	ListenFolder.Empty();
	FParse::Value(FCommandLine::Get(), TEXT("TheaterAirRadioListenDir="), ListenFolder);
	ListenFrom = static_cast<double>(ListenAirFrom);
	ListenTill = static_cast<double>(ListenAirTill);
	bListening = bListenDone = false;
	const FString File = FPaths::ProjectContentDir() / TEXT("Data/AirBattles") / Key + TEXT(".json");
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *File))
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: no recorded battle %s (is Content/Data/AirBattles staged with the build?)"), *File);
		if (!ShotFolder.IsEmpty())
		{
			QuitAt = 0.0;
			SetActorTickEnabled(true);
		}
		return false;
	}
	SkyFinish(false); // (a turn of the clouds painted aside on a battle begun before: done before its state goes)
	State = MakeShared<FAirBattleState>();
	B17FineRead(); // (the Battle rules card's "Finer B-17", read once as the battle begins: every shape it makes follows it)
	B17SheenRead(); // (and its "B-17 paint sheen", after that: her paint's own finish)
	MustangMetalRead(); // (the Battle rules card's "Silver Mustang": her bare metal file and its finish)
	PlanesFineRead(); // (and its "Finer bombers and attack aircraft", read the same way as the finer B-17)
	RealPaceRead(); // (and its "Raids fly at the slower, real pace": the clock's x1 for the whole battle)
	TimeEyeKey = TimeEyeGroup = -1; // (the timing eye, -TheaterAirTimeEye, begun afresh with each battle)
	TimeEyeFrom = -1.0;
	bTimeEyeQuit = false;
	std::string Error;
	if (!AirFeed::ReadRecording(AirParts::Narrow(Text), State->Recording, Error))
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: %s: %s"), *File, *AirParts::Wide(Error));
		State.Reset();
		if (!ShotFolder.IsEmpty())
		{
			QuitAt = 0.0;
			SetActorTickEnabled(true);
		}
		return false;
	}
	FAirBattleState& S = *State;
	S.bReplay = true;
	AirParts::RaiseHeights(S.Recording.Board);
	AirFeed::RaiseViews(S.Recording.Board, S.Recording.Views);
	S.Board = S.Recording.Board;
	::UnitTable::SetMonth(S.Board.Year, S.Board.Month + 1); // (its aircraft wear the paint of its month; the feed's months count from 0)
	OwnMachines::TellAirShow(S.Board.Year); // (and a country without models of its own flies the types it had, the row ownmachines)
	S.Show = AirShow::Show(S.Recording.Seed ? S.Recording.Seed : 238);
	AirFeed::Apply(S.Board, S.Show);
	S.Show.SetSmooth(!AirOldFlying());
	S.Show.SetBoxKeep(BoxKeepOn());
	S.Show.SetTightBox(TightBoxOn());
	S.Show.SetBoxClose(BoxCloseOn());
	S.Show.SetStragFall(StragFallOn());
	S.Show.SetEscortOver(EscortOverOn());
	S.bSteadyEye = SteadyEyeOn();
	LogRows(S);
	CameraRowsRead(); // (the camera's five rows, read once as the battle opens: AirBattleCamera.cpp; all off, nothing changes)
	GunLineSay(S.Show);
	FormationSay(S.Show);
	BoxApartRead(S.Show); // (the bombers kept apart, read once as the battle opens; off, nothing changes)
	CrashesRead(S.Show); // (one going down that strikes another, read once as the battle opens; off, nothing changes)
	GunTrueRead(S.Show); // (the gunners' fire from their own guns, read once as the battle opens; off, nothing changes)
	PressOnRead(S.Show); // (the fighters about the bombers as drawn, read once as the battle opens; off, nothing changes)
	PassFireRead(S.Show); // (fighters fire on every pass, read once as the battle opens; off, nothing changes)
	EngineOutRead(S.Show); // (an engine's death marked: the wing drop, the way lost, the airscrew run down; off, nothing changes)
	ShipStruckRead(S.Show); // (a ship hit as the dive bomber's bomb lands on her; off, nothing changes)
	S.Desk.SetLanded(S.Show.ShipStruck()); // (and the words on the screen wait for it too)
	GunsTurnRead(S); // (the guns drawn turned to their fire, read once as the battle opens; off, nothing changes)
	ShipFlakRead(S); // (the ships' wall of fire, read once as the battle opens; off, nothing changes)
	S.Show.SetBombRun(BombRunOn());
	LogBombRun(S.Show);
	ShowRowsRead(S);
	S.SkyPlace = AirFeed::PlacingOf(S.Board, S.Recording.Views.front().Groups, S.Recording.Seed);
	S.bBombEye = BombEyeOn();
	RideRead(S);
	S.SkyPlace.bBreak = BombBreakOn() && AirFeed::BreakOver(S.Board, S.Recording.Views.front().Groups);
	S.Desk.SetRaidClock(RaidClockOn());
	S.Desk.SetSecond(S.Clock.SecondS(S.Board.Scale)); // (the clock and the countdown told in real seconds at x1)
	LogBombSight(S, RaidClockOn());
	bBombEyeOn = false;
	CityRead(); // (the row "flyCityBurns", read once as the battle opens; off, nothing of it runs)
	NightRead(S.Recording.Views.front().Groups); // (release 2, a raid by night, the row "flyNight": AirBattleNight.cpp; by day, nothing of it runs)
	HoldRead(); // (the row "flyHoldFight", read once as the battle opens; off, nothing of it runs)
	FightViewRead(); // (the row "flyFightView", read once as the battle opens; off, nothing of it runs)
	RoughRead(); // (the row "flyRoughAir", read once as the battle opens; off, nothing of it runs)
	ShipFilmRead(); // (the row "flyShipFilm", read once as the battle opens; off, nothing of it runs)
	ClashFilmRead(); // (the row "flyClashFilm", read once as the battle opens; off, nothing of it runs)
	CrashFilmRead(); // (the row "flyCrashFilm", read once as the battle opens; off, nothing of it runs)
	RoamRead(); // (the row "flyRoam", read once as the battle opens; off, nothing of it runs)
	LastRead(); // (the row "flyLastShot", read once as the battle opens; off, nothing of it runs)
	BailFilmRead(); // (the row "flyBailFilm", read once as the battle opens; off, nothing of it runs)
	S.Desk.Begin(S.Board, S.Recording.Views.front().Head.Me);
	PilotRows(S); // (the fighter pilots' rows, read once as the battle begins)
	RadioRead(S, S.Recording.Seed ? S.Recording.Seed : 238); // (the crew radio's row, read once as the battle begins; off, nothing)
	S.Card = S.Desk.CardOf(S.Recording.Card, &S.Recording.Views.front());
	S.BattleT = S.Recording.Views.front().Head.T;
	return Open(Key);
}

bool AAirBattle::BeginLive(FCampaignSession* InSession, const FString& Kind, int32 Target, const TArray<int32>& Ids)
{
	TArray<FString> Numbers;
	for (const int32 Id : Ids)
	{
		Numbers.Add(FString::FromInt(Id));
	}
	return BeginLiveCall(InSession, TEXT("airStart"), FString::Printf(TEXT("[\"%s\",%d,[%s]]"), *Kind, Target, *FString::Join(Numbers, TEXT(","))));
}

bool AAirBattle::BeginLiveCall(FCampaignSession* InSession, const FString& Function, const FString& ArgumentsJson)
{
	Session = InSession;
	if (!Session)
	{
		return false;
	}
	FString Reply, Error;
	// (the Battle rules card's air rules rows, told to the rules before the battle opens: AirRulesArgs)
	{
		const FString RulesArgs = AirRulesArgs();
		FString RulesReply, RulesError;
		if (!Session->CallBattle(TEXT("airRules"), RulesArgs, RulesReply, RulesError))
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: the rules were not told the Battle rules card's air rules (%s): %s"), *RulesArgs, *RulesError);
		}
		else if (RulesArgs.Contains(TEXT("true")))
		{
			// (in the log only with a row on, for the Mac's check, so that with all of them off the log is as it was)
			UE_LOG(LogTheater, Display, TEXT("Air battle: the air rules %s (flyRealUnits, flyDayLuck, flyAces, flyRejoin, flyCrashes): the rules answer %s"), *RulesArgs, *RulesReply);
		}
	}
	// (Brian, 25 December 2026, "why is the bomber movie showing only a few bombers?": the row "flyFullRaid", every
	// aircraft drawn, up to 400 of them; AIR-SCENE.md item 184. The rules draw, so they are told: src/battle/air/drawn.ts.
	// Told while it is off too, as another battle may have had it on; a rules bundle without TC.airDrawn answers an error,
	// which is logged with the row on, and the battle opens as before.)
	{
		const bool bFull = FLandLive::RuleNow(TEXT("flyFullRaid"));
		FString DrawnReply, DrawnError;
		const bool bTold = Session->CallBattle(TEXT("airDrawn"), bFull ? TEXT("[true]") : TEXT("[false]"), DrawnReply, DrawnError);
		if (bFull)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: \"Every aircraft drawn\" (flyFullRaid) on: the rules answer %s"), bTold ? *DrawnReply : *DrawnError);
		}
	}
	if (!Session->CallBattle(Function, ArgumentsJson, Reply, Error))
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: TC.%s failed: %s"), *Function, *Error);
		return false;
	}
	if (Reply.IsEmpty() || Reply == TEXT("null"))
	{
		// (a battle of your own its rules would not open: the setup page says why, from TC.customWhy)
		UE_LOG(LogTheater, Warning, TEXT("Air battle: TC.%s opened no battle"), *Function);
		return false;
	}
	SkyFinish(false); // (a turn of the clouds painted aside on a battle begun before: done before its state goes)
	State = MakeShared<FAirBattleState>();
	B17FineRead(); // (the Battle rules card's "Finer B-17", read once as the battle begins: every shape it makes follows it)
	B17SheenRead(); // (and its "B-17 paint sheen", after that: her paint's own finish)
	MustangMetalRead(); // (the Battle rules card's "Silver Mustang": her bare metal file and its finish)
	PlanesFineRead(); // (and its "Finer bombers and attack aircraft", read the same way as the finer B-17)
	RealPaceRead(); // (and its "Raids fly at the slower, real pace": the clock's x1 for the whole battle)
	TimeEyeKey = TimeEyeGroup = -1; // (the timing eye, -TheaterAirTimeEye, begun afresh with each battle)
	TimeEyeFrom = -1.0;
	bTimeEyeQuit = false;
	FAirBattleState& S = *State;
	AirFeed::Json Opened;
	std::string Why;
	AirFeed::Frame First;
	const auto Raised = [](AirFeed::Sky& Board) { AirParts::RaiseHeights(Board); return true; }; // (before the first view is read)
	if (!AirFeed::Parse(AirParts::Narrow(Reply), Opened, Why) || !AirFeed::ReadSky(Opened["sky"], S.Board) || !Raised(S.Board) || !AirFeed::ReadView(Opened["view"], S.Board, First))
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: TC.airStart's answer could not be read (%s)"), *AirParts::Wide(Why));
		State.Reset();
		return false;
	}
	S.bReplay = false;
	::UnitTable::SetMonth(S.Board.Year, S.Board.Month + 1); // (its aircraft wear the paint of its month; the feed's months count from 0)
	OwnMachines::TellAirShow(S.Board.Year); // (and a country without models of its own flies the types it had, the row ownmachines)
	AirFeed::Apply(S.Board, S.Show);
	S.Show.SetSmooth(!AirOldFlying());
	S.Show.SetBoxKeep(BoxKeepOn());
	S.Show.SetTightBox(TightBoxOn());
	S.Show.SetBoxClose(BoxCloseOn());
	S.Show.SetStragFall(StragFallOn());
	S.Show.SetEscortOver(EscortOverOn());
	S.bSteadyEye = SteadyEyeOn();
	LogRows(S);
	CameraRowsRead(); // (the camera's five rows, read once as the battle opens: AirBattleCamera.cpp; all off, nothing changes)
	GunLineSay(S.Show);
	FormationSay(S.Show);
	BoxApartRead(S.Show); // (the bombers kept apart, read once as the battle opens; off, nothing changes)
	CrashesRead(S.Show); // (one going down that strikes another, read once as the battle opens; off, nothing changes)
	GunTrueRead(S.Show); // (the gunners' fire from their own guns, read once as the battle opens; off, nothing changes)
	PressOnRead(S.Show); // (the fighters about the bombers as drawn, read once as the battle opens; off, nothing changes)
	PassFireRead(S.Show); // (fighters fire on every pass, read once as the battle opens; off, nothing changes)
	EngineOutRead(S.Show); // (an engine's death marked: the wing drop, the way lost, the airscrew run down; off, nothing changes)
	ShipStruckRead(S.Show); // (a ship hit as the dive bomber's bomb lands on her; off, nothing changes)
	S.Desk.SetLanded(S.Show.ShipStruck()); // (and the words on the screen wait for it too)
	GunsTurnRead(S); // (the guns drawn turned to their fire, read once as the battle opens; off, nothing changes)
	ShipFlakRead(S); // (the ships' wall of fire, read once as the battle opens; off, nothing changes)
	S.Show.SetBombRun(BombRunOn());
	LogBombRun(S.Show);
	ShowRowsRead(S);
	S.SkyPlace = AirFeed::PlacingOf(S.Board, First.Groups, 0);
	S.bBombEye = BombEyeOn();
	RideRead(S);
	S.SkyPlace.bBreak = BombBreakOn() && AirFeed::BreakOver(S.Board, First.Groups);
	S.Desk.SetRaidClock(RaidClockOn());
	S.Desk.SetSecond(S.Clock.SecondS(S.Board.Scale)); // (the clock and the countdown told in real seconds at x1)
	LogBombSight(S, RaidClockOn());
	bBombEyeOn = false;
	CityRead(); // (the row "flyCityBurns", read once as the battle opens; off, nothing of it runs)
	NightRead(First.Groups); // (release 2, a raid by night, the row "flyNight": AirBattleNight.cpp; by day, nothing of it runs)
	HoldRead(); // (the row "flyHoldFight", read once as the battle opens; off, nothing of it runs)
	FightViewRead(); // (the row "flyFightView", read once as the battle opens; off, nothing of it runs)
	RoughRead(); // (the row "flyRoughAir", read once as the battle opens; off, nothing of it runs)
	ShipFilmRead(); // (the row "flyShipFilm", read once as the battle opens; off, nothing of it runs)
	ClashFilmRead(); // (the row "flyClashFilm", read once as the battle opens; off, nothing of it runs)
	CrashFilmRead(); // (the row "flyCrashFilm", read once as the battle opens; off, nothing of it runs)
	RoamRead(); // (the row "flyRoam", read once as the battle opens; off, nothing of it runs)
	LastRead(); // (the row "flyLastShot", read once as the battle opens; off, nothing of it runs)
	BailFilmRead(); // (the row "flyBailFilm", read once as the battle opens; off, nothing of it runs)
	S.Desk.Begin(S.Board, First.Head.Me);
	PilotRows(S); // (the fighter pilots' rows, read once as the battle begins)
	// (Release 2, the scramble offer; Brian, 24 November 2026 22:21Z: "i want every air battle playable". With the Battle
	// rules card's "Scramble your fighters" on, a battle he fights as the defender reads as his: the staff's chance his own,
	// the raid the enemy's. Off, the desk reads as it always has. TC.scrambleStart is an enemy raid he meets himself.)
	S.Desk.SetDefendRead(DefendOn());
	S.bScramble = Function == TEXT("scrambleStart");
	RadioRead(S, 0); // (the crew radio's row, read once as the battle begins; off, nothing)
	S.Show.Take(First.Head.T, First.Groups, First.Events, First.Ships, &First.Marks); // (release 2: a raid on troops' view.marks; none elsewhere)
	if (S.Radio)
	{
		S.Radio->Take(First.Events); // (the first view's losses and their chutes, as every later view's in Feed)
	}
	for (const AirShow::Ship& Ship : First.Ships)
	{
		// (a ship's light guns' tracers in her navy's colours: their keys name her as an aircraft's name it)
		GunNations.Add(ShipGuns::OwnerOf(Ship.Id), AirParts::KitNation(Ship.Nation));
		NoteShip(ShipNames, CapitalShips, Ship);
	}
	S.Desk.Take(First);
	S.BattleT = S.FedT = First.Head.T;
	// (the bridge's battle opens paused: it is run here a battle second at a time, ahead of what is shown)
	FString Ignored;
	Session->CallBattle(TEXT("battleSpeed"), TEXT("[1]"), Ignored, Error);
	if (!Open(TEXT("live")))
	{
		return false;
	}
	if (Stage && !First.ShipRows.empty())
	{
		TArray<FStageShip> Ships;
		for (const AirFeed::ShipRow& Row : First.ShipRows)
		{
			FStageShip& Ship = Ships.AddDefaulted_GetRef();
			Ship.Id = Row.Id;
			Ship.Class = AirParts::Wide(Row.Class);
			Ship.Nation = AirParts::Wide(Row.Nation);
			Ship.Name = AirParts::Wide(Row.Name);
			Ship.At = FVector2D(Row.X, Row.Y);
			Ship.Face = Row.Face;
			Ship.bDock = Row.bDock;
		}
		Stage->SetShips(Ships);
	}
	return true;
}

// (Release 2, the effects kit's air parts of 26 November; Brian: more of a film's dramatic detail in the battles.) The Battle
// rules card's rows for them, read once a battle as it opens, before its kits begin, into its state (each -1 until read).
// Said only when on: off, the battle and its log are as before, to the byte.
static void AirRowsRead(FAirBattleState& S)
{
	if (S.OilFilmOn < 0)
	{
		S.OilFilmOn = FLandLive::RuleNow(TEXT("flyOilFilm")) ? 1 : 0;
		if (S.OilFilmOn == 1)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: oil and fuel at the hit: on (the Battle rules card's row flyOilFilm, or -TheaterAirOilFilm): each strike's Part to the effects kit, battle-fx-air-spurt.json laid on both kits."));
		}
	}
	if (S.VapourOn < 0)
	{
		S.VapourOn = FLandLive::RuleNow(TEXT("flyVapour")) ? 1 : 0;
		S.VapourKeys.clear();
		S.VapourWas.clear();
		if (S.VapourOn == 1)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: contrails: on (the Battle rules card's row flyVapour, or -TheaterAirVapour): every aircraft over the day's trail height, %.0f m, to the effects kit's VapourMove; battle-fx-air-vapour.json laid on both kits."),
				S.Show.TrailM);
		}
	}
	if (S.GroundFireOn < 0)
	{
		S.GroundFireOn = FLandLive::RuleNow(TEXT("flyGroundFire")) ? 1 : 0;
		if (S.GroundFireOn == 1)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: filmed fire on the ground and on ships: on (the Battle rules card's row flyGroundFire, or -TheaterAirGroundFire): the ground kit's fires from the sea battles' sheet."));
		}
	}
	if (S.ShipGunsOn < 0)
	{
		// (its flash and smoke are out of the filmed sheet, so it needs the filmed fire)
		S.ShipGunsOn = FLandLive::RuleNow(TEXT("flyShipGuns")) && S.GroundFireOn == 1 ? 1 : 0;
		if (S.ShipGunsOn == 1)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: ships' machine guns up close: on (the Battle rules card's row flyShipGuns, or -TheaterAirShipGuns): every stream leaves a gun on the ship's model; battle-fx-ship-guns.json laid on both kits."));
		}
	}
	if (S.ShipGunsTurnOn < 0)
	{
		// (they are guns of the finer ships' models, and those of the row above)
		S.ShipGunsTurnOn = FLandLive::RuleNow(TEXT("flyShipGunsTurn")) && S.ShipGunsOn == 1 && FLandLive::RuleNow(TEXT("flyFineShips")) ? 1 : 0;
		if (S.ShipGunsTurnOn == 1)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: ships' machine guns turn to the aircraft: on (the Battle rules card's row flyShipGunsTurn, or -TheaterAirShipGunsTurn), on the ships near the eye."));
		}
	}
	if (S.ShipSideGunsOn < 0)
	{
		S.ShipSideGunsOn = FLandLive::RuleNow(TEXT("flyShipSideGuns")) && S.ShipGunsTurnOn == 1 ? 1 : 0;
		if (S.ShipSideGunsOn == 1)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: the ships' heavy rounds at aircraft leave guns that are laid on them: on (the Battle rules card's row flyShipSideGuns, or -TheaterAirShipSideGuns)."));
		}
	}
	if (S.ShipGunsOutOn < 0)
	{
		S.ShipGunsOutOn = FLandLive::RuleNow(TEXT("flyShipGunsOut")) && S.ShipGunsOn == 1 && FLandLive::RuleNow(TEXT("flyFineShips")) ? 1 : 0;
		if (S.ShipGunsOutOn == 1)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: a ship's gun that is hit is out for the rest of the battle: on (the Battle rules card's row flyShipGunsOut, or -TheaterAirShipGunsOut)."));
		}
	}
	// (The aircraft's looks of 11 December 2026, Brian's raid of 10 December; Battle/AirLooks.h. Each said only when on.)
	if (S.NoseArtSkinOn < 0)
	{
		S.NoseArtSkinOn = FLandLive::RuleNow(TEXT("flyNoseArtSkin")) ? 1 : 0;
		if (S.NoseArtSkinOn == 1)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: nose art painted on the skin: on (the Battle rules card's row flyNoseArtSkin, or -TheaterAirNoseArtSkin): each painting a mesh of its own on her own ink, no picture and no M_TallyMark (with Bomber nose art on)."));
		}
	}
	if (S.HitSkinOn < 0)
	{
		S.HitSkinOn = FLandLive::RuleNow(TEXT("flyHitSkin")) ? 1 : 0;
		if (S.HitSkinOn == 1)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: bullet holes on every aircraft near you: on (the Battle rules card's row flyHitSkin, or -TheaterAirHitSkin): each strike's hole, torn metal and soot a mesh on her own ink, near and far shapes, within 400 m of the eye."));
		}
	}
	if (S.MarkFitOn < 0)
	{
		S.MarkFitOn = FLandLive::RuleNow(TEXT("flyMarkFit")) ? 1 : 0;
		if (S.MarkFitOn == 1)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: wing marks lie on the skin: on (the Battle rules card's row flyMarkFit, or -TheaterAirMarkFit): each flat national mark laid onto the curve of the skin under it."));
		}
	}
	// (the aircraft's paint shaded and worn, 15 December 2026: Battle/AirLooks.h's flyPlaneShade and flyPlaneWorn)
	if (S.PlaneShadeOn < 0)
	{
		S.PlaneShadeOn = FLandLive::RuleNow(TEXT("flyPlaneShade")) ? 1 : 0;
		if (S.PlaneShadeOn == 1)
		{
			// (development only: -TheaterAirPlaneShadeStrength=1.3 lays the baked shade 1.3 times as deep, for the Mac's eye)
			float ShadeStrength = 1.0f;
			FParse::Value(FCommandLine::Get(), TEXT("TheaterAirPlaneShadeStrength="), ShadeStrength);
			S.PlaneShadeStrength = FMath::Clamp(static_cast<double>(ShadeStrength), 0.0, AirLooks::ShadeStrengthMost);
			UE_LOG(LogTheater, Display, TEXT("Air battle: shadow in the aircraft's corners: on (the Battle rules card's row flyPlaneShade, or -TheaterAirPlaneShade): each point's paint darkened by its file's own shade, baked in Blender (Tools/plane_shade.py), strength %.2f; a file with no shade is drawn as before."),
				S.PlaneShadeStrength);
		}
	}
	// (aircraft that look flown, 23 December 2026: Battle/AirGrit.h's flyPlaneGrit)
	if (S.PlaneGritOn < 0)
	{
		S.PlaneGritOn = FLandLive::RuleNow(TEXT("flyPlaneGrit")) ? 1 : 0;
		if (S.PlaneGritOn == 1)
		{
			// (development only: -TheaterAirPlaneGritLook=soot,film,lines,tone,marks lays each part of the dirt that many
			// times as strong, 0 to 2, for the Mac's eye; "1.4,,0.5" leaves the film as shipped, "1,1,1,1" is the dirt as built)
			FString GritAsked;
			std::string GritWhy;
			if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirPlaneGritLook="), GritAsked, false) && !AirGrit::ParseLaw(TCHAR_TO_UTF8(*GritAsked), S.PlaneGritLaw, GritWhy))
			{
				UE_LOG(LogTheater, Warning, TEXT("Air battle: -TheaterAirPlaneGritLook=%s is not read (%s): the dirt is laid as shipped."), *GritAsked, UTF8_TO_TCHAR(GritWhy.c_str()));
			}
			// (each aircraft her own share of the dirt, by her number: AirGrit::OwnOf. Development only:
			// -TheaterAirPlaneGritOwn=1 gives every aircraft of a type the same dirt, as before there were shares; 2 to 5 that
			// many shares, for the Mac's eye and its clock)
			int32 GritOwns = AirGrit::OwnMany;
			if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirPlaneGritOwn="), GritOwns))
			{
				S.PlaneGritOwns = FMath::Clamp(GritOwns, 1, AirGrit::OwnMany);
			}
			UE_LOG(LogTheater, Display, TEXT("Air battle: aircraft that look flown: each aircraft flies one of %d shares of that dirt, by her number (-TheaterAirPlaneGritOwn=1: every aircraft of a type the same)."), S.PlaneGritOwns);
			UE_LOG(LogTheater, Display, TEXT("Air battle: aircraft that look flown: on (the Battle rules card's row flyPlaneGrit, or -TheaterAirPlaneGrit): each aircraft's own stains brought up, a streaked film of grime, dirt in her seams, her panels apart in tone, her markings dirtied with her; strengths %.2f, %.2f, %.2f, %.2f, %.2f."),
				S.PlaneGritLaw.Soot, S.PlaneGritLaw.Film, S.PlaneGritLaw.Lines, S.PlaneGritLaw.Tone, S.PlaneGritLaw.Marks);
		}
	}
	if (S.PlaneWornOn < 0)
	{
		S.PlaneWornOn = FLandLive::RuleNow(TEXT("flyPlaneWorn")) ? 1 : 0;
	}
	// (the light of the sky and the cloud below on the aircraft, 15 December 2026: Battle/AirSheen.h's flySkyFill; said
	// as its inks are made, in Open)
	if (S.SkyFillOn < 0)
	{
		S.SkyFillOn = FLandLive::RuleNow(TEXT("flySkyFill")) ? 1 : 0;
	}
	// (the bombs and torpedoes as the real ones were, 22 December 2026: Battle/AirBombs.h's flyBombLook, AIR-SCENE.md
	// item 103)
	if (S.BombLookOn < 0)
	{
		S.BombLookOn = FLandLive::RuleNow(TEXT("flyBombLook")) ? 1 : 0;
		if (S.BombLookOn == 1)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: bombs as the real ones were: on (the Battle rules card's row flyBombLook, or -TheaterAirBombLook): %d real bombs and torpedoes to their own sizes and paint (Battle/AirBombs.h), each aircraft letting go her own country's, the fine shape near the eye and a lighter one past it; each rocks as the air takes its fins and steadies. Off: every one a plain grey rod."),
				static_cast<int32>(AirBombs::Kinds().size()));
		}
	}
	// (aircraft glass seen through, 22 December 2026: Battle/AirGlass.h's flyGlass, AIR-SCENE.md item 112; said as its
	// material is found, in Open)
	if (S.GlassOn < 0)
	{
		S.GlassOn = FLandLive::RuleNow(TEXT("flyGlass")) ? 1 : 0;
	}
}

// (development only, no row) "-TheaterAirTrailM=<metres>": the day's vapour-trail height for this run in place of AirFeed's
// table (AirFeed::TrailHeight, by the place's weather zone and month; its heights are the historian's and stay as they
// are), so that a raid flown under the day's height can be seen trailing (or, with a height over it, not). 0: no trails
// that day. It reaches only PlaneOut::Vapour, which only the contrails (the row flyVapour) draw: nothing counted reads it.
static void AirTrailHeightAsked(FAirBattleState& S)
{
	double Metres = 0.0;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirTrailM="), Metres))
	{
		const double Was = S.Show.TrailM;
		S.Show.TrailM = FMath::Clamp(Metres, 0.0, 20000.0);
		UE_LOG(LogTheater, Display, TEXT("Air battle: the day's vapour-trail height %.0f m (-TheaterAirTrailM; the table's %.0f m)."), S.Show.TrailM, Was);
	}
}

bool AAirBattle::Open(const FString& Why)
{
	UWorld* Here = GetWorld();
	if (!Here || !State.IsValid())
	{
		return false;
	}
	FAirBattleState& S = *State;
	// (more of the painters' threads from here until the black lifts: WarmDone)
	AirBands::Hurry(true);
	// (the sheet of cloud shapes begun on the painters' threads now, for LaySky; once a run)
	AirParts::BeginSheet();
	// (and what WarmShapes will want: the raid's model files, and the new B-17 cut in the parts she may lose)
	ReadModels();
	if (HullFlies())
	{
		HullTearBegin();
	}
	// The mix (the sound director's mix.json, carried in Content/Data/Sound): the scene reads its numbers, never copies them.
	{
		FString MixText;
		bool bDeepMix = false; // (row "deepsound": mix-deep.json lies over it)
		if (BattleMix::Load(MixText, bDeepMix))
		{
			FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(MixText), Mix);
		}
		if (bDeepMix)
		{
			DeepOpen(MixText);
		}
		ArmsOpen(MixText); // (row "armsound")
		AlarmOpen(MixText); // (row "shipalarm")
		if (!Mix.IsValid())
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: Content/Data/Sound/mix.json is missing: the battle is silent."));
		}
		// The master limiter (mix.json buses.master): stacked guns, flak and passes never past the ceiling. On the
		// master while the battle runs, so whatever records the game's sound records it limited; taken off at EndPlay.
		USubmixEffectDynamicsProcessorPreset* MadeLimiter = nullptr;
		if (Mix.IsValid() && !Limiter)
		{
			USubmixEffectDynamicsProcessorPreset* Made = NewObject<USubmixEffectDynamicsProcessorPreset>(this);
			FSubmixEffectDynamicsProcessorSettings Settings;
			Settings.DynamicsProcessorType = ESubmixEffectDynamicsProcessorType::Limiter;
			Settings.PeakMode = ESubmixEffectDynamicsPeakMode::Peak;
			// (both channels limited by the louder: a gun hard to one side never passes the ceiling in that ear)
			Settings.LinkMode = ESubmixEffectDynamicsChannelLinkMode::Peak;
			Settings.ThresholdDb = static_cast<float>(AirParts::MixNumber(Mix, TEXT("buses.master.limiterCeilingDb"), -1.5));
			// (the attack near instant, 0.02 ms, about one sample: a gun crack's first peak lasts about 0.1 ms, and with a
			// 1 ms attack the detector hardly rose before it had passed, so the Mac's first runs with this limiter really on
			// still reached 0.00 dBFS whatever the look-ahead. With the attack instant, the look-ahead only has to hold the
			// gain down until the peak leaves the delay: the envelope's release over it is the one leak left, 40 x look-ahead
			// / release dB with the digital detector, so 1 ms and 500 ms leak under 0.1 dB. A digital 500 ms release is
			// the analog ~110 ms curve. Modelled in sound/limiter-model/; the ground scene's limiter takes the same numbers)
			Settings.bAnalogMode = AirParts::MixFlag(Mix, TEXT("buses.master.limiterAnalogDetector"), false);
			Settings.LookAheadMsec = static_cast<float>(AirParts::MixNumber(Mix, TEXT("buses.master.limiterLookAheadMs"), 1.0));
			Settings.AttackTimeMsec = static_cast<float>(AirParts::MixNumber(Mix, TEXT("buses.master.limiterAttackMs"), 0.02));
			Settings.ReleaseTimeMsec = static_cast<float>(AirParts::MixNumber(Mix, TEXT("buses.master.limiterReleaseMs"), 500.0));
			Settings.InputGainDb = 0.0f;
			Settings.OutputGainDb = 0.0f;
			Settings.KneeBandwidthDb = 0.0f; // (a hard ceiling: the default 10 dB knee began pressing 5 dB under it)
			// (the preset's own Settings as well as SetSettings: SetSettings fills only the copy the effects read, and
			// a preset's first effect refills that copy from Settings (EFFECT_PRESET_METHODS' Init), so with SetSettings
			// alone the master most likely ran the default dynamics settings, not this limiter: the Bremen chase film
			// passed the ceiling 28 times, for up to 96 ms. Set again once the effect is made, whichever comes first)
			Made->Settings = Settings;
			Made->SetSettings(Settings);
			Limiter = Made;
			UAudioMixerBlueprintLibrary::AddMasterSubmixEffect(this, Limiter);
			Made->SetSettings(Settings);
			MadeLimiter = Made;
		}
		// (how many voices the engine plays at once: DefaultEngine.ini's audio quality level and AudioMaxChannels. The Mac
		// run's log line shows whether it is the 128 asked for, or still the engine's 32)
		if (Here)
		{
			FAudioDeviceHandle Device = Here->GetAudioDevice();
			if (Device.IsValid())
			{
				UE_LOG(LogTheater, Display, TEXT("Air battle sound: the engine plays up to %d voices at once."), Device->GetMaxChannels());
				if (MadeLimiter)
				{
					// (read back from the copy the effects read, GetSettings, not from the numbers asked for: if the master
					// still ran the engine's default dynamics, this line says compressor, -6 dBFS, a 10 dB knee)
					const FSubmixEffectDynamicsProcessorSettings Running = MadeLimiter->GetSettings();
					const bool bIsLimiter = Running.DynamicsProcessorType == ESubmixEffectDynamicsProcessorType::Limiter;
					UE_LOG(LogTheater, Display, TEXT("Air battle sound: master %s on, read back from the effect's settings: ceiling %.1f dBFS, knee %.1f dB, look-ahead %.2f ms, attack %.3f ms, release %.0f ms, %s detector."),
						bIsLimiter ? TEXT("limiter") : TEXT("COMPRESSOR (not the limiter asked for)"), Running.ThresholdDb, Running.KneeBandwidthDb, Running.LookAheadMsec,
						Running.AttackTimeMsec, Running.ReleaseTimeMsec, Running.bAnalogMode ? TEXT("analog") : TEXT("digital"));
				}
			}
			else
			{
				UE_LOG(LogTheater, Warning, TEXT("Air battle sound: the world has no audio device, so no master limiter and no sound."));
			}
		}
	}
	// The paint: the campaign's own surface, coloured by each point's colour, as the stage's ships are.
	{
		UMaterialInterface* Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_MapSurface.M_MapSurface"));
		if (!Surface)
		{
			Surface = UMaterial::GetDefaultMaterial(MD_Surface);
		}
		auto Ink = [this, Surface](float Roughness, float Specular)
		{
			UMaterialInstanceDynamic* Made = UMaterialInstanceDynamic::Create(Surface, this);
			Made->SetScalarParameterValue(TEXT("Roughness"), Roughness);
			Made->SetScalarParameterValue(TEXT("Specular"), Specular);
			Made->SetScalarParameterValue(TEXT("Grain"), 0.0f);
			Made->SetScalarParameterValue(TEXT("Tooth"), 0.0f);
			return Made;
		};
		// (the aircraft's paint flat, as service paint was: at 0.5 rough and 0.45 specular a low sun ahead lit an olive
		// drab P-40's near wing sand, (198,180,161), with a pale sheen farther out (the art director on 2b177386's Pearl
		// 05, 22 November 04:16Z: Warhawk.json is 4F5236, "matte #555A47"). At 0.78 and 0.3 the sky's sheen at a grazing
		// look still lit the P-40's upper wing sand, (199,177,152), and the Devastator's navy blue-grey (566A78) a neutral
		// (140,140,133): the art director on a1acb552's frames, 22 November 08:13Z, "try roughness 0.9 and specular 0.15
		// for flat paints". "-TheaterPlaneInk=0.9,0.15" tries another, roughness then specular)
		double PaintRough = 0.9, PaintSpec = 0.15;
		{
			FString Asked;
			if (FParse::Value(FCommandLine::Get(), TEXT("TheaterPlaneInk="), Asked, false))
			{
				TArray<FString> Parts;
				Asked.ParseIntoArray(Parts, TEXT(","), false);
				double* const Into[] = { &PaintRough, &PaintSpec };
				for (int32 K = 0; K < Parts.Num() && K < 2; ++K)
				{
					if (!Parts[K].TrimStartAndEnd().IsEmpty())
					{
						*Into[K] = FMath::Clamp(FCString::Atod(*Parts[K]), 0.0, 1.0);
					}
				}
			}
			UE_LOG(LogTheater, Display, TEXT("Air battle: the aircraft's paint %.2f rough, %.2f specular."), PaintRough, PaintSpec);
		}
		PlaneInk = Ink(static_cast<float>(PaintRough), static_cast<float>(PaintSpec));
		PaintRoughness = static_cast<float>(PaintRough);
		PaintSpecular = static_cast<float>(PaintSpec);
		PlainInk = Ink(0.85f, 0.2f);
		// (the row "flyPlaneWorn": a second ink of the same finish for the aircraft on their own meshes; its worn paint is
		// set once the rows are read, below, and with the row off it is let go)
		PlaneWornInk = Ink(static_cast<float>(PaintRough), static_cast<float>(PaintSpec));
		if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Highlight.M_Highlight")))
		{
			DiscInk = UMaterialInstanceDynamic::Create(Glow, this);
			DiscInk->SetScalarParameterValue(TEXT("Brightness"), 1.0f);
		}
		float Turns = 1.9f;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterScrewTurns="), Turns);
		ScrewTurns = FMath::Clamp(static_cast<double>(Turns), 0.0, 30.0);
	}
	// The effects: the kit's own, drawn out to the air distance, on the air clock (its mesh, the one it hangs on Root,
	// drawn behind the clouds while the eye is under them: DrawSky).
	const TArray<TObjectPtr<USceneComponent>> BeforeAir = Root->GetAttachChildren();
	AirTrailHeightAsked(S); // (-TheaterAirTrailM, development only: nothing without the word)
	AirRowsRead(S); // (the rows of the kit's air parts: their looks are laid over the recipe before each kit begins)
	// (the row "flyPlaneWorn", Battle/AirLooks.h: the aircraft on their own meshes in M_MapSurface's worn paint, soft
	// patches a little darker and paler than the paint and small specks of bare metal where it is worn; the far copies
	// keep PlaneInk. "-TheaterAirPlaneWornLook=0.55,0.005,-0.92" tries another wear, patch size and chipping, development only)
	if (S.PlaneWornOn != 1)
	{
		PlaneWornInk = nullptr;
	}
	else if (PlaneWornInk)
	{
		double AskedWear = AirLooks::WornWear, AskedBlot = AirLooks::WornBlotTiling, AskedChipAt = AirLooks::WornChipAt;
		FString WornAsked;
		if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirPlaneWornLook="), WornAsked, false))
		{
			TArray<FString> WornParts;
			WornAsked.ParseIntoArray(WornParts, TEXT(","), false);
			double* const WornInto[] = { &AskedWear, &AskedBlot, &AskedChipAt };
			for (int32 K = 0; K < WornParts.Num() && K < 3; ++K)
			{
				if (!WornParts[K].TrimStartAndEnd().IsEmpty())
				{
					*WornInto[K] = FCString::Atod(*WornParts[K]);
				}
			}
		}
		AskedWear = FMath::Clamp(AskedWear, 0.0, 1.0);
		AskedBlot = FMath::Clamp(AskedBlot, 0.0002, 0.05);
		AskedChipAt = FMath::Clamp(AskedChipAt, -2.0, 0.0);
		PlaneWornInk->SetScalarParameterValue(TEXT("Wear"), static_cast<float>(AskedWear));
		PlaneWornInk->SetScalarParameterValue(TEXT("BlotTiling"), static_cast<float>(AskedBlot));
		PlaneWornInk->SetScalarParameterValue(TEXT("ChipAt"), static_cast<float>(AskedChipAt));
		PlaneWornInk->SetScalarParameterValue(TEXT("TopLight"), static_cast<float>(AirLooks::WornTopLight));
		PlaneWornInk->SetVectorParameterValue(TEXT("ChipColour"), FLinearColor(static_cast<float>(AirLooks::WornChipRgb[0]), static_cast<float>(AirLooks::WornChipRgb[1]), static_cast<float>(AirLooks::WornChipRgb[2]), 1.0f));
		UE_LOG(LogTheater, Display, TEXT("Air battle: worn paint on the aircraft: on (the Battle rules card's row flyPlaneWorn, or -TheaterAirPlaneWorn): the aircraft on their own meshes in the surface's worn paint, wear %.2f, patches %.4f turns a cm, chips at %.2f; the far copies in the plain ink."),
			AskedWear, AskedBlot, AskedChipAt);
	}
	// (the rows flyB17Sheen, flyMustangMetal and flySkyFill, Battle/AirSheen.h, AIR-SCENE.md items 101 and 102: their
	// inks on M_AirPaint, M_MapSurface's own nodes with an aircraft's own finish carried in the first texture coordinate
	// and the sky's light on her in its emissive; each made from the ink it stands for, its numbers read off that ink, so
	// that at nothing carried and no fill it gives that ink's look exactly. All three off, nothing here runs and nothing is
	// said. An M_AirPaint missing or older than this build turns all three off, said once: every aircraft as before.)
	SheenInk = nullptr;
	SheenCopyInk = nullptr;
	BareInk = nullptr;
	BareCopyInk = nullptr;
	bPlaneInksAir = false;
	FillSkyWas = FLinearColor(-1.0f, -1.0f, -1.0f);
	FillBelowWas = FLinearColor(-1.0f, -1.0f, -1.0f);
	FillLogged = -1.0f;
	if (PlaneInk && ((S.B17SheenOn == 1 && SheenNow) || (S.MustangMetalOn == 1 && BareNow) || S.SkyFillOn == 1))
	{
		UMaterialInterface* AirPaint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_AirPaint.M_AirPaint"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		// (the stale-asset sentinels, read before anything is set, so that they are the asset's own: "SheenEdge" and
		// "FillEdition" are never set by the game; an M_AirPaint built before this build's nodes lacks them or holds others)
		UMaterialInstanceDynamic* AirProbe = AirPaint ? UMaterialInstanceDynamic::Create(AirPaint, this) : nullptr;
		const bool bAirCurrent = AirProbe && FMath::Abs(AirProbe->K2_GetScalarParameterValue(TEXT("SheenEdge")) - static_cast<float>(AirSheen::Tune().Edge)) <= 0.001f
			&& FMath::Abs(AirProbe->K2_GetScalarParameterValue(TEXT("FillEdition")) - static_cast<float>(AirSheen::FillEdition)) <= 0.001f;
		if (!bAirCurrent)
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: B-17 paint sheen, silver Mustang, light from the sky and the cloud below: on, but /Game/Campaign/Materials/M_AirPaint is %s (run TC_REBUILD=M_AirPaint Tools/build_content.sh with the editor closed): every aircraft keeps its paint and its light as before."),
				AirProbe ? TEXT("older than this build") : TEXT("missing"));
			S.B17SheenOn = 0;
			S.MustangMetalOn = 0;
			S.SkyFillOn = 0;
			SheenNow = nullptr;
			BareNow = nullptr;
		}
		else
		{
			// (the fill's numbers: -TheaterAirSkyFill=strength,sky,below,sunhold,mirror, each optional, development only)
			AirSheen::FillTune FillLook;
			if (S.SkyFillOn == 1)
			{
				FString FillAsked;
				if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirSkyFill="), FillAsked, false))
				{
					std::string FillWhy;
					if (!AirSheen::ParseFill(std::string(TCHAR_TO_UTF8(*FillAsked)), FillLook, FillWhy))
					{
						UE_LOG(LogTheater, Warning, TEXT("Air battle: light from the sky and the cloud below: -TheaterAirSkyFill=%s: %s."), *FillAsked, UTF8_TO_TCHAR(FillWhy.c_str()));
					}
				}
			}
			FillStrength = FillLook.Strength;
			FillSkyShare = FillLook.Sky;
			FillBelowShare = FillLook.Below;
			FillSunHold = FillLook.SunHold;
			FillMirror = FillLook.Mirror;
			const bool bFillInks = S.SkyFillOn == 1;
			auto AirInkOf = [this, AirPaint, bFillInks](UMaterialInstanceDynamic* Like, const AirSheen::Tune* OwnLook)
			{
				UMaterialInstanceDynamic* AirMade = UMaterialInstanceDynamic::Create(AirPaint, this);
				// (the ink it stands for: its finish and, for her own mesh's, flyPlaneWorn's worn paint)
				static const TCHAR* const Copied[] = { TEXT("Roughness"), TEXT("Specular"), TEXT("Grain"), TEXT("Tooth"), TEXT("Wear"), TEXT("BlotTiling"), TEXT("ChipAt"), TEXT("TopLight") };
				for (const TCHAR* Each : Copied)
				{
					AirMade->SetScalarParameterValue(Each, Like->K2_GetScalarParameterValue(Each));
				}
				AirMade->SetVectorParameterValue(TEXT("ChipColour"), Like->K2_GetVectorParameterValue(TEXT("ChipColour")));
				if (OwnLook)
				{
					AirMade->SetScalarParameterValue(TEXT("SheenGain"), static_cast<float>(OwnLook->Gain));
					AirMade->SetScalarParameterValue(TEXT("SheenFloor"), static_cast<float>(OwnLook->Floor));
					AirMade->SetScalarParameterValue(TEXT("SheenSpec"), static_cast<float>(OwnLook->Spec));
					AirMade->SetScalarParameterValue(TEXT("SheenMetal"), static_cast<float>(OwnLook->Metal));
					AirMade->SetScalarParameterValue(TEXT("SheenMetalFrom"), static_cast<float>(OwnLook->MetalFrom));
					AirMade->SetScalarParameterValue(TEXT("SheenGlare"), static_cast<float>(OwnLook->Glare));
					AirMade->SetScalarParameterValue(TEXT("SheenGraze"), static_cast<float>(OwnLook->Graze));
				}
				// (the fill nothing until LightTheBattle sets it; its mirror's share now)
				AirMade->SetScalarParameterValue(TEXT("FillMirror"), bFillInks ? static_cast<float>(FillMirror) : 0.0f);
				return AirMade;
			};
			UMaterialInstanceDynamic* const NearLike = SkinInk();
			UMaterialInstanceDynamic* const FarLike = PlaneInk.Get();
			if (S.B17SheenOn == 1 && SheenNow)
			{
				SheenInk = AirInkOf(NearLike, &SheenNow->Look);
				SheenCopyInk = AirInkOf(FarLike, &SheenNow->Look);
			}
			if (S.MustangMetalOn == 1 && BareNow)
			{
				BareInk = AirInkOf(NearLike, &BareNow->Look);
				BareCopyInk = AirInkOf(FarLike, &BareNow->Look);
				const AirSheen::Tune& BareLook = BareNow->Look;
				const FString BareWhen = ::UnitTable::OneLook() ? FString(TEXT("every month (the campaign's one look)"))
					: BareFromMonth >= 0 ? FString::Printf(TEXT("from %d-%02d, olive drab before"), BareFromMonth / 12, BareFromMonth % 12 + 1) : FString(TEXT("never (Mustang.json names no natural metal scheme)"));
				UE_LOG(LogTheater, Display, TEXT("Air battle: silver Mustang: on (the Battle rules card's Silver Mustang, or -TheaterAirMustangMetal): MustangBare.json on M_AirPaint, floor %.2f, glare guard %.2f, metal %.2f from %.2f (-TheaterAirMustangMetalInk=gain,floor,spec,metal,glare,graze,metalfrom); her marks satin, no metal; %s."),
					BareLook.Floor, BareLook.Glare, BareLook.Metal, BareLook.MetalFrom, *BareWhen);
			}
			if (bFillInks)
			{
				// (every aircraft lit alike: the plain inks on M_AirPaint too, at nothing carried their own look)
				UMaterialInstanceDynamic* const WornAir = PlaneWornInk ? AirInkOf(PlaneWornInk.Get(), nullptr) : nullptr;
				PlaneInk = AirInkOf(FarLike, nullptr);
				PlaneWornInk = WornAir;
				bPlaneInksAir = true;
				UE_LOG(LogTheater, Display, TEXT("Air battle: light from the sky and the cloud below on aircraft: on (the Battle rules card's row flySkyFill, or -TheaterAirSkyFill): every aircraft ink on M_AirPaint, strength %.2f, sky %.2f of the sun's, below %.2f of the light from below (its lamp dark, its light in the fill), sunlit side holds %.2f back, bare metal mirrors %.2f (-TheaterAirSkyFill=strength,sky,below,sunhold,mirror)."),
					FillStrength, FillSkyShare, FillBelowShare, FillSunHold, FillMirror);
			}
		}
	}
	// (the row flyGlass, Battle/AirGlass.h, AIR-SCENE.md item 112: the panes' own see-through material, M_AirGlass. Off,
	// nothing here runs and nothing is said. One missing or older than this build turns the row off, said once: every
	// aircraft keeps her painted glass.)
	GlassInk = nullptr;
	GlassSkyWas = FLinearColor(-1.0f, -1.0f, -1.0f);
	GlassBelowWas = FLinearColor(-1.0f, -1.0f, -1.0f);
	if (S.GlassOn == 1)
	{
		UMaterialInterface* PaneBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_AirGlass.M_AirGlass"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		UMaterialInstanceDynamic* PaneMade = PaneBase ? UMaterialInstanceDynamic::Create(PaneBase, this) : nullptr;
		// (the stale-asset sentinel, never set by the game: an M_AirGlass built before this build's nodes holds another)
		if (!PaneMade || FMath::Abs(PaneMade->K2_GetScalarParameterValue(TEXT("GlassEdition")) - static_cast<float>(AirGlass::Edition)) > 0.001f)
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: see-through glass: on, but /Game/Campaign/Materials/M_AirGlass is %s (run TC_REBUILD=M_AirGlass Tools/build_content.sh with the editor closed): every aircraft keeps her painted glass."),
				PaneMade ? TEXT("older than this build") : TEXT("missing"));
			S.GlassOn = 0;
		}
		else
		{
			// (its numbers, for stills without a rebuild: -TheaterAirGlassLook=veil,face,rim,glint,far, each optional)
			AirGlass::Tune PaneLook;
			FString PaneAsked;
			if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirGlassLook="), PaneAsked, false))
			{
				std::string PaneWhy;
				if (!AirGlass::ParseLook(std::string(TCHAR_TO_UTF8(*PaneAsked)), PaneLook, PaneWhy))
				{
					UE_LOG(LogTheater, Warning, TEXT("Air battle: see-through glass: -TheaterAirGlassLook=%s: %s."), *PaneAsked, UTF8_TO_TCHAR(PaneWhy.c_str()));
				}
			}
			// (and the types that keep their painted glass, AirGlass::StaysPainted: -TheaterAirGlassNot=Betty,Nell)
			FString PaintedAsked;
			if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirGlassNot="), PaintedAsked, false))
			{
				S.GlassNot = TCHAR_TO_UTF8(*PaintedAsked);
				UE_LOG(LogTheater, Display, TEXT("Air battle: see-through glass: painted still, for this run, on %s (-TheaterAirGlassNot)."), *PaintedAsked);
			}
			PaneMade->SetScalarParameterValue(TEXT("GlassVeil"), static_cast<float>(PaneLook.Veil));
			PaneMade->SetScalarParameterValue(TEXT("GlassFace"), static_cast<float>(PaneLook.Face));
			PaneMade->SetScalarParameterValue(TEXT("GlassRim"), static_cast<float>(PaneLook.Rim));
			// (its tint from afar, AirGlass::VeilFromM: Brian's Mac, 23 December 2026, a Lancaster's glass from 45 m bare wire.
			// A material built before it has no such number, reads 0 here, and is the same glass at any distance as it was)
			if (PaneMade->K2_GetScalarParameterValue(TEXT("GlassVeilFar")) < 0.001f)
			{
				UE_LOG(LogTheater, Warning, TEXT("Air battle: see-through glass: /Game/Campaign/Materials/M_AirGlass was built before its tint from afar: glass stays as clear from afar as close up (run TC_REBUILD=M_AirGlass Tools/build_content.sh with the editor closed)."));
			}
			PaneMade->SetScalarParameterValue(TEXT("GlassVeilFar"), static_cast<float>(PaneLook.Far));
			GlassGlint = PaneLook.Glint * AirGlass::GlintLight;
			GlassInk = PaneMade;
			UE_LOG(LogTheater, Display, TEXT("Air battle: see-through glass: on (the Battle rules card's row flyGlass, or -TheaterAirGlass): the panes of an aircraft near the eye on M_AirGlass, tint %.2f close up and %.2f from %.0f m out, mirroring %.2f looked at squarely and %.2f at the rim, sun's glint %.2f (-TheaterAirGlassLook=veil,face,rim,glint,far); far shapes keep painted glass."),
				PaneLook.Veil, PaneLook.Far, AirGlass::VeilFromM + 1.0 / AirGlass::VeilPerM, PaneLook.Face, PaneLook.Rim, PaneLook.Glint);
		}
	}
	Effects = MakeUnique<FBattleEffects>();
	// (the Battle rules card's rows that change the recipe, ShowRowsRead: each overlay laid over both kits, the air's and
	// the ground's, so a burst or a gun drawn by either is drawn alike; none on, the recipe as it was)
	// (and a torpedo's own column of water against a ship's side, at Pearl Harbor and Midway, -TheaterSeaTorpedoColumn=1,
	// off by default: the fleet action's switch, Battle/SeaSplashRows.h)
	bool bTorpedoColumn = false;
	{
		FString Column;
		bTorpedoColumn = FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaTorpedoColumn="), Column, false) && Column == TEXT("1");
	}
	// (AIR-SCENE.md item 160: the sea battles' filmed columns of water here too, wherever they are on there. The Mac's Midway of
	// 24 December: a torpedo's column was white splinters above and black ones below, like two halves badly joined)
	{
		FString Columns;
		S.bFilmWater = S.GroundFireOn == 1 && FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaSplashFilm="), Columns, false) && Columns == TEXT("1")
			&& !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldSplash"));
		if (S.bFilmWater)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: torpedoes, bombs and aircraft in the sea throw up the sea battles' filmed columns of water (their row splashfilm; -TheaterAirOldSplash: as before)."));
		}
	}
	auto LayRows = [&S, bTorpedoColumn](FBattleEffects& Kit)
	{
		if (S.bFlakLook)
		{
			Kit.LayOver(TEXT("battle-fx-air-flak.json"));
		}
		if (S.bGunSmoke)
		{
			Kit.LayOver(TEXT("battle-fx-air-guns.json"));
		}
		if (S.bGunCases)
		{
			Kit.LayOver(TEXT("battle-fx-air-cases.json"));
		}
		if (S.bTracerLook)
		{
			Kit.LayOver(TEXT("battle-fx-air-tracers.json")); // ("Tracers as thin sparks", flyTracerLook)
		}
		if (S.bShipFlak)
		{
			Kit.LayOver(TEXT("battle-fx-air-shipflak.json")); // ("Ships throw up a wall of anti-aircraft fire", flyShipFlak)
		}
		if (S.ShipGunsOn == 1)
		{
			Kit.LayOver(TEXT("battle-fx-ship-guns.json")); // (the light guns on a ship's deck seen from near, flyShipGuns)
		}
		// (AIR-SCENE.md item 170: anti-aircraft bursts out of the filmed smoke, wherever the kit has a filmed fire on; near the
		// eye the painted ones were a grey blur. Over the two above, whose kinds it films)
		if (!FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldFlakPuffs")))
		{
			Kit.LayOver(TEXT("battle-fx-air-flakfilm.json"));
		}
		// (AIR-SCENE.md item 179: a hit or dead engine's smoke and every aircraft's old smoke out of the filmed smoke too, wherever
		// the kit has a filmed fire on. Seen from ahead of her the soft strips were a row of spikes, and near an old trail a rope
		// of soft balls. And the filmed flame starts as a tongue out of the engine, not with a straight edge)
		if (!FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldEngineSmoke")))
		{
			Kit.LayOver(TEXT("battle-fx-air-enginesmoke.json"));
		}
		// (AIR-SCENE.md item 192: what a shell or a bullet leaves on the aircraft it strikes out of the same filmed smoke, wherever
		// the kit has a filmed fire on; it was a painted star and a black blob)
		if (!FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldStrikes")))
		{
			Kit.LayOver(TEXT("battle-fx-air-strike.json"));
		}
		// (AIR-SCENE.md item 199: where two aircraft can strike one another, what is torn out of them there)
		if (S.Show.Crashes())
		{
			Kit.LayOver(TEXT("battle-fx-air-tear.json"));
		}
		if (bTorpedoColumn || S.bFilmWater)
		{
			Kit.LayOver(UTF8_TO_TCHAR(SeaSplashRows::TorpedoFile));
		}
		if (S.bFilmWater)
		{
			Kit.LayOver(UTF8_TO_TCHAR(SeaSplashRows::SplashesFile));
			Kit.LayOver(TEXT("battle-fx-air-splash.json")); // (over those two: seen from as far off as an air battle is watched)
			if (FLandLive::RuleNow(TEXT("flyDeckCrew")))
			{
				Kit.LayOver(TEXT("battle-fx-crew.json")); // (and a man's, who jumps off a ship: Battle/DECK-CREW.md)
			}
		}
		// (AIR-SCENE.md item 220: far bullets as streaks and not dots, a hit engine's smoke in one torn trail and not a string of
		// beads, a holed radiator's vapour from nothing at the engine and not from a square end. Last, over the rows it refines)
		if (S.Show.PassFire())
		{
			Kit.LayOver(TEXT("battle-fx-air-fine.json"));
		}
	};
	LayRows(*Effects);
	UE_LOG(LogTheater, Display, TEXT("Air battle: the smoke of hit engines and old smoke %s (-TheaterAirOldEngineSmoke: soft strips, as before)."),
		FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldEngineSmoke")) ? TEXT("in soft strips, as before") : TEXT("rolls and hangs as filmed smoke, wherever filmed fires are on"));
	UE_LOG(LogTheater, Display, TEXT("Air battle: a shell that strikes an aircraft %s (-TheaterAirOldStrikes: a painted star and a dark blob, as before)."),
		FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldStrikes")) ? TEXT("is a painted star and a dark blob, as before") : TEXT("bursts in fire and torn smoke and tears off her skin, wherever filmed fires are on"));
	if (S.OilFilmOn == 1)
	{
		Effects->LayOver(TEXT("battle-fx-air-spurt.json")); // (the kit's spray at the hit, air_hit.spurt: the row flyOilFilm)
	}
	if (S.VapourOn == 1)
	{
		Effects->LayOver(TEXT("battle-fx-air-vapour.json")); // (the kit's contrails, air_vapour, and their haze: the row flyVapour)
	}
	if (!Effects->Begin(Root, UnitsPerMetre, [this](const FVector& Point)
		{
			return FVector(Point.X, Point.Y, Stage && Stage->IsRaised() ? Stage->GroundZ(Point) : 0.0);
		}))
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: the effects kit did not begin (its recipe or material is missing): no guns, smoke or flak are drawn."));
		Effects.Reset();
	}
	else
	{
		for (const TObjectPtr<USceneComponent>& Child : Root->GetAttachChildren())
		{
			UProceduralMeshComponent* Found = Cast<UProceduralMeshComponent>(Child.Get());
			if (Found && !BeforeAir.Contains(Child))
			{
				AirFxMesh = Found;
			}
		}
		AirParts::UseAirDistance(Effects.Get());
		Effects->SetGroundShared(true); // (tc.Speed.PuffsCores: AAirStage::GroundZ only reads)
		// (the owner, 24 December 2026: the sea's filmed fire on burning engines and falling aircraft too. tc.Battle.AirFire,
		// the row "airfire". The ground's own kit below has the sea's own, by the row "flyGroundFire")
		Effects->OfferFilmFires(FBattleEffects::EFilmFires::Air);
		// (with the kit's far trails on, game.air_far.trails_on: past 1.2 km a trail is some 40 pieces, not 128, so the scene
		// may light 60 at once, the battle-scale plan's room at 150 aircraft; the art director passed them, 19:25Z 22 November.
		// -TheaterTrailRoom= tries another, 10 to 120)
		{
			const bool bFar = AirParts::FarTrailsOn();
			int32 Room = !AirParts::HasTrailSpan(Effects.Get()) ? 10 : bFar ? 60 : 24;
			FParse::Value(FCommandLine::Get(), TEXT("TheaterTrailRoom="), Room);
			S.Trails.Most = FMath::Clamp(Room, 10, 120);
			UE_LOG(LogTheater, Display, TEXT("Air battle: room for %d trails at once (the kit's far trails %s, far guns %s)."), S.Trails.Most,
				bFar ? TEXT("on") : TEXT("off"), AirParts::FarGunsOn() ? TEXT("on") : TEXT("off"));
		}
		Effects->SetWind(WorldVector(AirSky::Wind.X, AirSky::Wind.Y, 0.0) * (1.0 / 100.0));
		// The ground's own kit (bomb bursts, crashes, splashes, fires, the stage's oil), so the clouds can lie over it
		// while the air fight lies over them: its mesh is the one it hangs on Root.
		TArray<TObjectPtr<USceneComponent>> Before = Root->GetAttachChildren();
		GroundFx = MakeUnique<FBattleEffects>();
		LayRows(*GroundFx);
		if (S.OilFilmOn == 1)
		{
			GroundFx->LayOver(TEXT("battle-fx-air-spurt.json")); // (a strike KitAt hands this kit sprays as the other's does)
		}
		if (S.VapourOn == 1)
		{
			GroundFx->LayOver(TEXT("battle-fx-air-vapour.json")); // (laid as on the air's kit, so the two read the same recipe)
		}
		// (AIR-SCENE.md item 162: a bomb that bursts on a ship's deck was a tank shell's few sparks, one grey dot at 300 m, and
		// burning petrol a flat yellow flower. With the filmed smoke both are fire that rolls over into its own smoke)
		if (S.GroundFireOn == 1 && !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldBursts")))
		{
			GroundFx->LayOver(TEXT("battle-fx-air-struck.json"));
			UE_LOG(LogTheater, Display, TEXT("Air battle: bombs on a ship's deck and burning petrol from the filmed smoke (-TheaterAirOldBursts: as before)."));
		}
		// (AIR-SCENE.md item 171; the owner, 25 December 2026, of a ship that is hit: "i also think debris should come off")
		if (!FParse::Param(FCommandLine::Get(), TEXT("TheaterAirNoShipDebris")))
		{
			GroundFx->LayOver(TEXT("battle-fx-air-shipbits.json"));
			UE_LOG(LogTheater, Display, TEXT("Air battle: what strikes a ship tears deck, planks and plates off her (-TheaterAirNoShipDebris: as before)."));
		}
		// (AIR-SCENE.md item 177; the owner, 25 December 2026, of a struck carrier: "Shouldn't smoke be coming out of the windows?
		// It's not just coming out a random side of the ship")
		if (S.GroundFireOn == 1 && !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirNoHullSmoke")))
		{
			GroundFx->LayOver(TEXT("battle-fx-hullsmoke.json"));
			UE_LOG(LogTheater, Display, TEXT("Air battle: a ship that is hit smokes out of her own windows, doors, hangars and gun ports (-TheaterAirNoHullSmoke: as before)."));
		}
		// (AIR-SCENE.md item 163: a level raid's bombs on a town, seen from more than 500 m, each a flash in a column of dark
		// dust from the filmed smoke; from low over the town only the first fifteen of a hundred had been drawn at all)
		if (S.GroundFireOn == 1 && !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldBombDust")))
		{
			GroundFx->LayOver(TEXT("battle-fx-air-bombs.json"));
			S.bRiverMud = true;
			UE_LOG(LogTheater, Display, TEXT("Air battle: a raid's bombs on a town from the filmed smoke, every one of them drawn (-TheaterAirOldBombDust: as before)."));
		}
		// (AIR-SCENE.md item 191: an aircraft that goes into the ground was a small bomb's ring of painted spikes, half a second of
		// fire and one tall candle's flame without smoke. With the filmed smoke her petrol goes up along the way she was going
		// and she burns for minutes under a black column)
		if (S.GroundFireOn == 1 && !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldCrash")))
		{
			GroundFx->LayOver(TEXT("battle-fx-air-crash.json"));
			S.bRealCrash = true;
			UE_LOG(LogTheater, Display, TEXT("Air battle: an aircraft that crashes goes up in burning petrol and lies burning under her own smoke (-TheaterAirOldCrash: as before)."));
		}
		if (GroundFx->Begin(Root, UnitsPerMetre, [this](const FVector& Point)
			{
				return FVector(Point.X, Point.Y, Stage && Stage->IsRaised() ? Stage->GroundZ(Point) : 0.0);
			}))
		{
			AirParts::UseAirDistance(GroundFx.Get());
			GroundFx->SetGroundShared(true); // (as the air's kit above)
			// (AIR-SCENE.md item 151; the Mac's Bremen of 24 December 2026: seen from the bombers the burning city's drawn
			// flames read as orange confetti. Asked for here, before the kit's first frame; off, or without the sheet, the
			// fires are laid as before, to the byte)
			if (S.GroundFireOn == 1)
			{
				GroundFx->SetFilm(true, S.bFilmWater); // (without M_SeaFilm: a line in the log, and those columns and a ship's debris painted)
			}
			GroundFx->SetWind(WorldVector(AirSky::Wind.X, AirSky::Wind.Y, 0.0) * (1.0 / 100.0));
			for (const TObjectPtr<USceneComponent>& Child : Root->GetAttachChildren())
			{
				UProceduralMeshComponent* Found = Cast<UProceduralMeshComponent>(Child.Get());
				if (Found && !Before.Contains(Child))
				{
					GroundFxMesh = Found;
				}
			}
		}
		else
		{
			GroundFx.Reset();
		}
	}
	Raise();
	// The flight core's ground: the stage's hills; with no stage the board's own land, as LayGround lays it (the
	// pre-check on round 14: Bremen's bombs had burst as water columns); else the sea.
	if (Stage && Stage->HasGround())
	{
		TWeakObjectPtr<AAirStage> Under(Stage);
		const double U = UnitsPerMetre;
		S.Show.Ground = [Under, U](double X, double Y)
		{
			return Under.IsValid() ? FMath::Max(0.0, Under->GroundZ(FVector(Y * U, X * U, 0.0)) / U) : 0.0;
		};
	}
	else
	{
		const std::shared_ptr<const AirGround::BoardLand> Land = std::make_shared<const AirGround::BoardLand>(S.Board.Land);
		if (!Land->IsEmpty())
		{
			S.Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
			if (OnHarbour())
			{
				// (item 216: its breakwaters and cranes, for the torpedo planes that come in over them)
				const std::shared_ptr<const AirShore::Standing> Stands = std::make_shared<const AirShore::Standing>(S.Board.Port.Yard, S.Board.Port.Tanks);
				S.Show.Works = [Stands](double X, double Y) { return Stands->At(X, Y); };
			}
			S.SkyPlace.GroundTop = AirGround::BoardLand::LandHigh;
		}
	}
	LaySky();
	TrailsRead(); // (the row "flyGrandTrails", once its day's sky is laid; off, nothing of it runs)
	TipsRead(); // (the row "flyTipVapor", after the trails whose mesh it shares; off, nothing)
	LayZenith();
	LayHazeBand();
	KeyWarmth = S.Board.Painted() ? 6500.0f : 4900.0f;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterKeyWarmth="), KeyWarmth);
	KeyWarmth = FMath::Clamp(KeyWarmth, 1700.0f, 12000.0f);
	Small = NewObject<UProceduralMeshComponent>(this, TEXT("AirSmallThings"));
	Small->SetupAttachment(Root);
	Small->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Small->SetCastShadow(false);
	Small->RegisterComponent();
	OpenTroops(); // (release 2: the column under a raid on troops, where the sky has marks: AirBattleTroops.cpp)
	HideTheTable();
	LayDeckShade();
	// (the rows flyB17Sheen, flyMustangMetal and flySkyFill: the B-17's glare guard and the fill's sunlit side follow the
	// sun the key light was just aimed from, a stage battle's too; nothing with all three off, their inks then null)
	SheenSunSet();
	if (SheenInk && SheenNow)
	{
		const AirSheen::Tune& SheenLook = SheenNow->Look;
		const FVector SheenUp = TowardSun().GetSafeNormal();
		UE_LOG(LogTheater, Display, TEXT("Air battle: B-17 paint sheen: on (the Battle rules card's B-17 paint sheen, or -TheaterAirB17Sheen): M_AirPaint, gain %.2f, floor %.2f, specular %.2f, metal %.2f from %.2f, glare guard %.2f, grazing guard %.2f (-TheaterAirB17SheenInk=gain,floor,spec,metal,glare,graze,metalfrom); her sun %.0f deg up; her corners' shade %s; from %s."),
			SheenLook.Gain, SheenLook.Floor, SheenLook.Spec, SheenLook.Metal, SheenLook.MetalFrom, SheenLook.Glare, SheenLook.Graze, FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(SheenUp.Z, -1.0, 1.0))),
			SheenNow->NearShade.empty() ? TEXT("none") : State->PlaneShadeOn == 1 ? TEXT("her file's, as on her colour") : TEXT("off (the row flyPlaneShade is)"),
			UTF8_TO_TCHAR(SheenNow->SourceSha256.substr(0, 12).c_str()));
	}
	LayDeckSheet();
	LayCirrus();
	LayRainShafts();
	Eye = Here->SpawnActor<ACameraActor>();
	if (Eye)
	{
		Eye->GetCameraComponent()->SetFieldOfView(55.0f);
		// (the whole window, whatever its shape: a camera actor keeps 16:9 and bars the rest)
		Eye->GetCameraComponent()->bConstrainAspectRatio = false;
		Eye->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
		Eye->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0.0f;
		// (the 3D builder, 19 November 2026: the art director's battle grade, on battle cameras only)
		BattleLook::Grade(Eye->GetCameraComponent()->PostProcessSettings);
		// (a raid over land with no stage: the grade's warmth, tuned on Pearl Harbor's blue sea and sky, turned the fields
		// under Bremen's low winter sun khaki, then desert tan (the coordinator's reading, 21:51Z; the art director on the
		// film of build 1786, 23:27Z: sat 0.40, blue under red by 43, against the ground's own neutral grey-olive). Over
		// land it is neutral, in sun and under a deck alike (the ground thread's numbers, 23:29Z: at 6,500 K sunlit ground
		// reads blue under red by 8 and shade over it by 11, both in her bands; blue 0.97 in sun turned the old town's
		// brick roofs to 24 under, the first thing to read orange): "-TheaterLandGrade=1.0,0.97" (red, blue) tries others)
		if (State.IsValid() && State->Board.Painted())
		{
			double Red = 1.0, Blue = 1.0;
			FString Asked;
			if (FParse::Value(FCommandLine::Get(), TEXT("TheaterLandGrade="), Asked, false))
			{
				FString A, B;
				if (Asked.Split(TEXT(","), &A, &B))
				{
					Red = A.IsEmpty() ? Red : FCString::Atod(*A);
					Blue = B.IsEmpty() ? Blue : FCString::Atod(*B);
				}
				else if (!Asked.IsEmpty())
				{
					Red = FCString::Atod(*Asked);
				}
			}
			FPostProcessSettings& Lens = Eye->GetCameraComponent()->PostProcessSettings;
			Lens.bOverride_ColorGain = true;
			Lens.ColorGain = FVector4(FMath::Clamp(Red, 0.5, 1.5), 1.0, FMath::Clamp(Blue, 0.5, 1.5), 1.0);
			UE_LOG(LogTheater, Display, TEXT("Air battle: over land, the grade's warmth eased to red %.2f, blue %.2f."), Red, Blue);
		}
		if (State.IsValid() && State->bNightLit)
		{
			NightLens(Eye->GetCameraComponent()->PostProcessSettings); // (a raid by night: its own exposure and grade)
		}
		else
		{
			FilmLook(Eye->GetCameraComponent()->PostProcessSettings); // (the row "flyFilmLook": the dark film look)
		}
	}
	{
		// The scene's own drawing size, for timing (build 1734: on Brian's 2881 by 1786 window the scene is drawn at the
		// campaign map's budget, some 1077 by 668, and filled out 2.7 times each way by Unreal's upscaler, which is the
		// softness of the Midway ships picture; the words are drawn at every pixel, which is why they stay sharp).
		// "-TheaterAirSize=85" draws the scene at 85 hundredths of the window's points each way while the battle
		// stands; without it the map's budget holds. The size it had comes back when the scene ends.
		int32 AirSize = 0;
		if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirSize="), AirSize) && AirSize >= 40 && AirSize <= 100)
		{
			if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
			{
				KeptScreenPercent = Variable->GetFloat();
				Variable->Set(static_cast<float>(AirSize), ECVF_SetByCode);
				UE_LOG(LogTheater, Display, TEXT("Air battle: the scene drawn at %d hundredths of the window's points (the map's %.0f)"), AirSize, KeptScreenPercent);
			}
		}
	}
	// The camera starts behind his own raid, looking along its way.
	for (const auto& Pair : S.Show.Groups())
	{
		if (Pair.second.Side == S.Desk.MySideIndex() && !Pair.second.bFighter)
		{
			Yaw = FMath::RadiansToDegrees(Pair.second.Face);
			break;
		}
	}
	// (the eye stood on its opening place before it is the view: spawned at the world's middle, the frame drawn before
	// the battle's first tick was drawn from there, at the stage's sea level; the first tick then cuts to the flyover)
	AimEye(0.0);
	SkyLowerOnce();
	if (APlayerController* Controller = Here->GetFirstPlayerController())
	{
		if (Eye)
		{
			Controller->SetViewTarget(Eye);
			AirParts::TellCut(Here);
		}
		AirParts::ShowFrame(Cast<ACampaignHUD>(Controller->GetHUD()), false);
	}
	// The picture run: the art director's frames, then quit.
	if (!ShotFolder.IsEmpty())
	{
		IFileManager::Get().MakeDirectory(*ShotFolder, true);
		Shots = {
			{ TEXT("01-approach"), -12.0, false, false, false },   // (seconds of real time before the formations meet)
			{ TEXT("02-the-meeting"), 6.0, false, false, false },  // (after they meet)
			{ TEXT("03-ride-a-fighter"), 22.0, true, false, false },
			{ TEXT("04-the-thick-of-it"), 45.0, false, false, false },
			{ TEXT("05-ride-again"), 70.0, true, false, false, true }, // (riding the other side)
			{ TEXT("05c-chase-view"), 95.0, true, false, false, false, true }, // (the chase view, its plate and a step)
			{ TEXT("06-the-ships"), 5.0, false, true, false },     // (after the first ship goes down)
			{ TEXT("06b-guns-fire-back"), 2.5, false, false, false, false, false, true }, // (after the first attack run on a ship begins)
			{ TEXT("07-the-fight-goes-on"), 120.0, false, false, false },
			{ TEXT("09-strike-marks"), 105.0, true, false, false, false, false, false, true }, // (riding the aircraft struck the most)
			{ TEXT("10-dead-engine"), 85.0, true, false, false, false, false, false, false, true }, // (riding an aircraft with an engine out)
			{ TEXT("10b-engine-dies"), 0.0, true, false, false, false, false, false, false, false, false, false, true }, // (riding a bomber as her engine dies: the moment is AirDiesShot's)
			{ TEXT("11-parachutes"), 3.0, false, false, false, false, false, false, false, false, true }, // (after three canopies first hang together)
			{ TEXT("12-ace-close"), 30.0, true, false, false, false, false, false, false, false, false, true }, // (an ace's marks, 8 m off them)
			{ TEXT("12b-ace-chase"), 36.0, true, false, false, false, true, false, false, false, false, true }, // (the chase view behind the ace)
		};
	}
	// (1.5.1) The opening held behind its black frame while the scene just made is taken in (WarmUp, WarmTick).
	if (!NoCurtain())
	{
		WarmUp();
	}
	else
	{
		AirBands::Hurry(false);
	}
	ShowScreen();
	bBegun = true;
	SetActorTickEnabled(true);
	UE_LOG(LogTheater, Display, TEXT("Air battle: %s, %s (%s), %d views%s."), *Why, *AirParts::Wide(S.Board.Title), *AirParts::Wide(S.Board.Date),
		S.bReplay ? static_cast<int32>(S.Recording.Views.size()) : 1, ShotFolder.IsEmpty() ? TEXT("") : *(TEXT(", pictures into ") + ShotFolder));
	return true;
}

void AAirBattle::Raise()
{
	FAirBattleState& S = *State;
	if (!S.Board.StageKey.empty())
	{
		Stage = GetWorld()->SpawnActor<AAirStage>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Stage && S.Board.StageKey == "harbour")
		{
			Stage->SetHarbour(S.Board.Land, S.Board.Port.Yard, S.Board.Port.Tanks);
		}
		if (Stage && (S.Board.StageKey == "sea" || S.Board.StageKey == "harbour"))
		{
			// (AIR-SCENE.md item 215: a fleet anywhere at sea, and item 216, one in any harbour, under the sun of its own latitude and month at half past noon, as
			// over a raid with no stage; never lower than Pearl Harbor's, 18 degrees, nor higher than Midway's, 68: the two
			// suns this water has been painted under)
			double X = 0.0, Y = 0.0, Z = 0.0;
			AirLand::SunAt(std::isfinite(S.Board.Latitude) ? S.Board.Latitude : 45.0, S.Board.Month + 1, 12.5, S.Board.NorthX, S.Board.NorthY, X, Y, Z);
			const double Bearing = FMath::RadiansToDegrees(FMath::Atan2(X, Y)), Height = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Z, -1.0, 1.0)));
			Stage->SetOpenSun(Bearing, FMath::Clamp(Height, 18.0, 68.0));
			UE_LOG(LogTheater, Display, TEXT("Air battle: a strike on a fleet %s (\"Fly strikes on ships yourself\", flyShips): latitude %.1f, the sun %.0f degrees up."),
				S.Board.StageKey == "sea" ? TEXT("at sea: the open sea") : *FString::Printf(TEXT("in harbour: %s, on the coast as the map has it"), *AirParts::Wide(S.Board.Port.Port)), S.Board.Latitude, FMath::Clamp(Height, 18.0, 68.0));
		}
		if (Stage && Stage->Raise(AirParts::Wide(S.Board.StageKey), FVector2D(S.Board.StageAimX, S.Board.StageAimY), S.Board.StageTurn,
			FVector2D(S.Board.TargetX, S.Board.TargetY), UnitsPerMetre, GroundFx ? GroundFx.Get() : Effects.Get()))
		{
			// (-TheaterSeaTorpedoColumn=1: a torpedo against a ship's side throws the naval column, sea_torpedo, as in the
			// fleet action, dark and oily low and falling back over her deck; a bomb's column is the looks table's. Off: none
			// named, as before)
			TMap<FString, FString> ShipColumns;
			FString Column;
			const bool bTorpedoColumn = FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaTorpedoColumn="), Column, false) && Column == TEXT("1");
			for (const std::pair<std::string, std::string>& Row : SeaSplashRows::Columns(S.bFilmWater, bTorpedoColumn || S.bFilmWater))
			{
				ShipColumns.Add(AirParts::Wide(Row.first), AirParts::Wide(Row.second));
			}
			Stage->SetColumnRows(ShipColumns);
			if (Effects)
			{
				Effects->SetSun(Stage->TowardSun());
			}
			if (GroundFx)
			{
				GroundFx->SetSun(Stage->TowardSun());
			}
			// (AIR-SCENE.md item 159: the breaking waves of many sizes and torn, not white chips of one; and item 178: painted as waves
			// break, which low over the sea the torn ones did not pass for)
			if (!FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldCaps")))
			{
				Stage->AirWaves(!FParse::Param(FCommandLine::Get(), TEXT("TheaterAirCutCaps")));
			}
			// (AIR-SCENE.md item 167: the sun on it as sparkle, not white lumps)
			if (!FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldShine")))
			{
				Stage->AirShine();
			}
			// (AIR-SCENE.md item 152, before the ships are laid. The rows are the ones AirRowsRead has read, or reads the same)
			Stage->SetWholeFires(FLandLive::RuleNow(TEXT("flyGroundFire")));
			// (AIR-SCENE.md item 171; the owner, 25 December 2026: "if a boat gets hit shouldnt it rock a bit or a lot?")
			const bool bRocks = !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirNoShipRock"));
			Stage->SetRocking(bRocks);
			UE_LOG(LogTheater, Display, TEXT("Air battle: ships %s."), bRocks ? TEXT("ride the swell, and rock when they are struck (-TheaterAirNoShipRock: they lie still, as before)") : TEXT("lie still, as before (-TheaterAirNoShipRock)"));
			// (AIR-SCENE.md item 196: the ships at sea make way, and lose it as they are struck)
			const bool bWakes = !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirNoWakes")) && Stage->SetWakes(true);
			UE_LOG(LogTheater, Display, TEXT("Air battle: ships at sea %s."), bWakes ? TEXT("make bow waves and wakes (-TheaterAirNoWakes: none, as before)") : TEXT("make no wakes, as before"));
			// (AIR-SCENE.md item 213: and the sea strikes them, in the wind their flags fly in)
			if (FLandLive::RuleNow(TEXT("flyHullSea")))
			{
				const FVector Lee = WorldVector(AirSky::Wind.X, AirSky::Wind.Y, 0.0).GetSafeNormal();
				if (Stage->SetHullSea(true, FVector2D(Lee.X, Lee.Y) * 6.0))
				{
					Stage->SetClosing(true); // (and it closes white over one going down)
					UE_LOG(LogTheater, Display, TEXT("Air battle: waves carry the ships near you and climb their sides (the Battle rules card's row flyHullSea, or -TheaterAirHullSea)."));
				}
			}
			if (FLandLive::RuleNow(TEXT("flyFineShips")))
			{
				// (at most two in the nearest form; in a picture run it is read in the frame that wants it; clean paint, as the
				// owner picked for the sea; struck ships keep their holes and their soot; and that paint on plating by the same
				// word as at sea, the row "shipplates")
				FString Plates;
				const bool bPlates = FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaShipPlates="), Plates, false) && Plates == TEXT("1");
				// (and the sea's light on it, the same way: the row "shipsealight")
				FString SeaLit;
				Stage->SetSeaLight(FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaShipSeaLight="), SeaLit, false) && SeaLit == TEXT("1"));
				Stage->SetFineShips(true, 2, !ShotFolder.IsEmpty(), false, true, bPlates);
				UE_LOG(LogTheater, Display, TEXT("Air battle: the sea battles' finer ships: on (the Battle rules card's row flyFineShips, or -TheaterAirFineShips); their steel %s, %s; their hits %s."),
					Stage->PlatedSteel() ? TEXT("plated, on clean paint (-TheaterSeaShipPlates=1)") : TEXT("plain"),
					Stage->SeaLitSteel() ? TEXT("lit off the waves and wet along the waterline (-TheaterSeaShipSeaLight=1)") : TEXT("with no light off the waves"), Stage->ScarredSteel() ? TEXT("leave holes and soot on them") : TEXT("leave no mark"));
				Stage->SetGunsTurn(FLandLive::RuleNow(TEXT("flyShipGunsTurn")) && FLandLive::RuleNow(TEXT("flyShipGuns")) && FLandLive::RuleNow(TEXT("flyGroundFire")));
				Stage->SetSideGuns(FLandLive::RuleNow(TEXT("flyShipSideGuns"))); // (only with the row above)
				Stage->SetGunsOut(FLandLive::RuleNow(TEXT("flyShipGunsOut")) && FLandLive::RuleNow(TEXT("flyShipGuns")) && FLandLive::RuleNow(TEXT("flyGroundFire")));
				// (Battle/DECK-CREW.md; the owner, 25 December 2026: "What about soldiers on deck", "Should
				// they be jumping off if going down?")
				if (FLandLive::RuleNow(TEXT("flyDeckCrew")))
				{
					S.bCrewStations = FLandLive::RuleNow(TEXT("flyCrewStations"));
					S.CrewsRung.Reset();
					Stage->SetCrews(true, true, false, !ShotFolder.IsEmpty(), S.bCrewStations);
					UE_LOG(LogTheater, Display, TEXT("Air battle: a living crew on every finer ship's deck (the Battle rules card's row flyDeckCrew, or -TheaterAirDeckCrew); %s."),
						S.bCrewStations ? TEXT("they run to their posts as the aircraft come (flyCrewStations, or -TheaterAirCrewStations)") : TEXT("all at their posts from the start"));
				}
			}
			// (AIR-SCENE.md item 208: a finer ship's deck in the noon sun is wood again, no longer burnt out to cream)
			if (!S.Board.bNight && !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirPaleDecks")) && Stage->PaintDecksForTheAir())
			{
				UE_LOG(LogTheater, Display, TEXT("Air battle: ships' decks are weathered wood in the sun (-TheaterAirPaleDecks: pale, as before)."));
			}
			// (AIR-SCENE.md item 209: by day each surface ship flies her nation's flag, as in the sea battles, down the wind her
			// smoke goes with, 6 m/s of it at the masthead [EST])
			if (!S.Board.bNight && !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirNoShipFlags")))
			{
				const FVector Lee = WorldVector(AirSky::Wind.X, AirSky::Wind.Y, 0.0).GetSafeNormal();
				Stage->SetFlags(true, FVector2D(Lee.X, Lee.Y) * 6.0);
				UE_LOG(LogTheater, Display, TEXT("Air battle: a flag on every ship (-TheaterAirNoShipFlags: none, as before)."));
			}
			// The ships as the battle lays them (the first view that carries them).
			if (S.bReplay)
			{
				for (const AirFeed::Frame& View : S.Recording.Views)
				{
					if (View.ShipRows.empty())
					{
						continue;
					}
					TArray<FStageShip> Ships;
					for (const AirFeed::ShipRow& Row : View.ShipRows)
					{
						FStageShip& Ship = Ships.AddDefaulted_GetRef();
						Ship.Id = Row.Id;
						Ship.Class = AirParts::Wide(Row.Class);
						Ship.Nation = AirParts::Wide(Row.Nation);
						Ship.Name = AirParts::Wide(Row.Name);
						Ship.At = FVector2D(Row.X, Row.Y);
						Ship.Face = Row.Face;
						Ship.bDock = Row.bDock;
					}
					Stage->SetShips(Ships);
					break;
				}
			}
			if (S.Board.Painted())
			{
				LayGround(); // (item 216: a harbour's country round the stage's water)
			}
			return;
		}
		UE_LOG(LogTheater, Warning, TEXT("Air battle: the stage %s could not be raised; the plain sea stands in."), *AirParts::Wide(S.Board.StageKey));
		if (Stage)
		{
			Stage->Destroy();
			Stage = nullptr;
		}
	}
	LayGround();
	// (the hour's sun: the stage's, the place's, or mid-morning from the south-east, as the campaign's daylight raids)
	if (Effects)
	{
		Effects->SetSun(TowardSun());
	}
	if (GroundFx)
	{
		GroundFx->SetSun(TowardSun());
	}
}

FVector AAirBattle::TowardSun() const
{
	if (Stage && Stage->IsRaised())
	{
		return Stage->TowardSun();
	}
	if (!State.IsValid())
	{
		return FRotator(30.0, 150.0, 0.0).Vector();
	}
	const FAirBattleState& S = *State;
	if (S.bNightLit)
	{
		// (a raid by night: the moon's, ahead of the raid and to its right, low)
		const AirShow::Vec Moon = AirNight::TowardMoon(S.NightInX, S.NightInY);
		return FVector(Moon.Y, Moon.X, Moon.Z).GetSafeNormal();
	}
	if (S.Board.StageKey.empty() && std::isfinite(S.Board.Latitude))
	{
		// (a raid over a place with no stage: its sun at half past noon in the middle of the month, never under 4 degrees
		// up; Bremen in December some 13 degrees up, a little west of south, the low winter light of the art director's
		// round 18d)
		double X = 0.0, Y = 0.0, Z = 0.0;
		AirLand::SunAt(S.Board.Latitude, S.Board.Month + 1, 12.5, S.Board.NorthX, S.Board.NorthY, X, Y, Z);
		const FVector Way = FVector(Y, X, FMath::Max(Z, 0.07)).GetSafeNormal();
		if (!Way.IsNearlyZero())
		{
			return Way;
		}
	}
	return FRotator(30.0, 150.0, 0.0).Vector();
}

FVector AAirBattle::LandNormal() const
{
	// (a stage's land has slopes of its own, and the moon's light is not opened up for)
	if (!State.IsValid() || (State->Board.bNight && !State->bNightLit) || (Stage && Stage->HasGround()) || FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldGroundLight")))
	{
		return FVector::UpVector;
	}
	float Least = static_cast<float>(AirGroundLight::Least);
	FParse::Value(FCommandLine::Get(), TEXT("TheaterGroundLight="), Least);
	const FVector Sun = GetActorTransform().InverseTransformVectorNoScale(TowardSun());
	const AirGroundLight::Way Faces = AirGroundLight::Facing(Sun.X, Sun.Y, Sun.Z, Least);
	return FVector(Faces.X, Faces.Y, Faces.Z);
}

// (the Pacific mends, 15 December 2026) Where the target is on the earth, for the ground's climate under a raid with no
// stage (Battle/AirLandClimate): the board's own place.lat and place.lon; else, in a live battle, the centre of the
// target's province on the campaign map (place.target), as the land battle's latLon is read; else not known (NaN), and
// the ground is northern Europe's as before. -TheaterAirGroundAt=<lat>,<lon> sets it, for the pictures: a recording's
// board painted as if it lay there (-TheaterAirGroundAt=-12.46,130.84: Bremen's board as Darwin's country).
static void GroundPlaceOf(UWorld* World, const FAirBattleState& S, double& Lat, double& Lon)
{
	Lat = std::numeric_limits<double>::quiet_NaN();
	Lon = std::numeric_limits<double>::quiet_NaN();
	FString At, A, B;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirGroundAt="), At, false) && At.Split(TEXT(","), &A, &B) && A.IsNumeric() && B.IsNumeric())
	{
		Lat = FCString::Atod(*A);
		Lon = FCString::Atod(*B);
		return;
	}
	if (std::isfinite(S.Board.Latitude) && std::isfinite(S.Board.Longitude))
	{
		Lat = S.Board.Latitude;
		Lon = S.Board.Longitude;
		return;
	}
	// (a recording's province is the recorder's map's: only a live battle's is read on this one)
	if (S.bReplay || S.Board.TargetProvince < 0 || !World)
	{
		return;
	}
	// (the first map on the table only, as before: an if, not a loop, for the Mac's -Wunreachable-code-loop-increment)
	TActorIterator<ACampaignMapActor> It(World);
	if (It)
	{
		const FCampaignMapData& Data = It->GetData();
		if (Data.Regions.IsValidIndex(S.Board.TargetProvince))
		{
			const FVector2D Centre = Data.Regions[S.Board.TargetProvince].Center;
			Lat = Data.LatitudeAt(Centre.Y);
			Lon = Data.LongitudeAt(Centre.X);
		}
	}
}

void AAirBattle::LayGround()
{
	// A battle with no stage: the sea far past the board, the board's land laid flat on it (place.ground.land, rings of
	// board points, LandHigh over the sea: the flight core's ground there is the same, AirGround::BoardLand), and the
	// target's outline. The land is cut into triangles by ear clipping.
	FAirBattleState& S = *State;
	const double U = UnitsPerMetre;
	auto Sheet = [this](const TCHAR* Name, const TArray<FVector>& Points, const TArray<int32>& Triangles, const FColor& Paint)
	{
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, Name);
		Mesh->SetupAttachment(Root);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->RegisterComponent();
		TArray<FVector> Normals;
		TArray<FColor> Colors;
		Normals.Init(FVector::UpVector, Points.Num());
		Colors.Init(Paint, Points.Num());
		Mesh->CreateMeshSection(0, Points, Triangles, Normals, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, PlainInk);
		Ground.Add(Mesh);
	};
	// (each triangle the way round that faces up, as FMiniatureMesh lays them)
	auto Up = [](const TArray<FVector>& V, int32 A, int32 B, int32 C, TArray<int32>& Out)
	{
		const FVector Facing = (V[B] - V[C]) ^ (V[A] - V[C]);
		Out.Append(Facing.Z >= 0.0 ? TArray<int32>{ A, B, C } : TArray<int32>{ A, C, B });
	};
	// (the plain board's sea and land in the climate's colours where the place is known: northern Europe's as before)
	AirLandClimate::Lay Climate;
	{
		double Lat = 0.0, Lon = 0.0;
		GroundPlaceOf(GetWorld(), S, Lat, Lon);
		Climate = AirLandClimate::Choose(Lat, Lon, S.Board.Month + 1).L;
	}
	const bool bHarbour = OnHarbour(); // (item 216: the sea is the stage's, and the land is cut along its shore)
	if (bHarbour)
	{
		auto Paint = [](const AirLandClimate::Colour& C) { return FColor(static_cast<uint8>(C.R), static_cast<uint8>(C.G), static_cast<uint8>(C.B)); };
		LayHarbour(Paint(Climate.LandSheet), Paint(Climate.Shore), Paint(Climate.SeaShallow));
	}
	else
	{
		const double Far = 300000.0 * U;
		const FVector Middle = World(S.Board.TargetX, S.Board.TargetY, 0.0);
		const TArray<FVector> V = { Middle + FVector(-Far, -Far, 0.0), Middle + FVector(Far, -Far, 0.0), Middle + FVector(Far, Far, 0.0), Middle + FVector(-Far, Far, 0.0) };
		TArray<int32> T;
		Up(V, 0, 1, 2, T);
		Up(V, 0, 2, 3, T);
		Sheet(TEXT("AirSea"), V, T, FColor(static_cast<uint8>(Climate.SeaSheet.R), static_cast<uint8>(Climate.SeaSheet.G), static_cast<uint8>(Climate.SeaSheet.B)));
	}
	int32 Ring = 0;
	for (const std::vector<std::pair<double, double>>& Land : S.Board.Land)
	{
		if (bHarbour || Land.size() < 3)
		{
			continue;
		}
		TArray<FVector> V;
		TArray<FVector2D> P;
		for (const std::pair<double, double>& Point : Land)
		{
			V.Add(World(Point.first, Point.second, AirGround::BoardLand::LandHigh));
			P.Add(FVector2D(Point.first, Point.second));
		}
		// Ear clipping: the ring's corners taken off one at a time where the triangle they make holds no other corner.
		double Area = 0.0;
		for (int32 K = 0; K < P.Num(); ++K)
		{
			const FVector2D& A = P[K];
			const FVector2D& B = P[(K + 1) % P.Num()];
			Area += A.X * B.Y - B.X * A.Y;
		}
		const double Turn = Area >= 0.0 ? 1.0 : -1.0;
		TArray<int32> Left;
		for (int32 K = 0; K < P.Num(); ++K)
		{
			Left.Add(K);
		}
		TArray<int32> T;
		int32 Guard = 0;
		while (Left.Num() > 3 && Guard++ < 100000)
		{
			bool bCut = false;
			for (int32 K = 0; K < Left.Num(); ++K)
			{
				const int32 IA = Left[(K + Left.Num() - 1) % Left.Num()], IB = Left[K], IC = Left[(K + 1) % Left.Num()];
				const FVector2D A = P[IA], B = P[IB], C = P[IC];
				const double Cross = ((B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X)) * Turn;
				if (Cross <= 0.0)
				{
					continue;
				}
				bool bInside = false;
				for (const int32 IO : Left)
				{
					if (IO == IA || IO == IB || IO == IC)
					{
						continue;
					}
					const FVector2D O = P[IO];
					const double D1 = ((B.X - A.X) * (O.Y - A.Y) - (B.Y - A.Y) * (O.X - A.X)) * Turn;
					const double D2 = ((C.X - B.X) * (O.Y - B.Y) - (C.Y - B.Y) * (O.X - B.X)) * Turn;
					const double D3 = ((A.X - C.X) * (O.Y - C.Y) - (A.Y - C.Y) * (O.X - C.X)) * Turn;
					if (D1 >= 0.0 && D2 >= 0.0 && D3 >= 0.0)
					{
						bInside = true;
						break;
					}
				}
				if (bInside)
				{
					continue;
				}
				Up(V, IA, IB, IC, T);
				Left.RemoveAt(K);
				bCut = true;
				break;
			}
			if (!bCut)
			{
				break;
			}
		}
		if (Left.Num() == 3)
		{
			Up(V, Left[0], Left[1], Left[2], T);
		}
		Sheet(*FString::Printf(TEXT("AirLand_%d"), Ring++), V, T, FColor(static_cast<uint8>(Climate.LandSheet.R), static_cast<uint8>(Climate.LandSheet.G), static_cast<uint8>(Climate.LandSheet.B)));
	}
	// The ground's pictures, for a raid over land with no set piece, in the country of the target's climate (not a
	// desert's; nor a set piece's that could not be raised). A target Japan held was left on the plain sheets when the
	// painter knew only northern Europe's country (round 1, e2ca9274): the defender stood in for "not in Europe". Now the
	// climate is read from the place, so Japan's targets are painted too wherever the place is known; where it is not,
	// they keep the plain sheets, as before, rather than northern Europe's fields.
	double PlaceLat = 0.0, PlaceLon = 0.0;
	GroundPlaceOf(GetWorld(), S, PlaceLat, PlaceLon);
	const bool bPlaceKnown = std::isfinite(PlaceLat) && std::isfinite(PlaceLon);
	if (S.Board.Painted() && S.Board.Terrain != "desert" && (bPlaceKnown || (S.Board.DefNat != "JAP" && S.Board.DefNat != "JPN")))
	{
		PaintLand();
	}
}

/** -TheaterAirLoudPaint: the ground's paint spread over every core at the frame's priority, as before 1.5.1. */
static bool LoudPaint()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterAirLoudPaint"));
	return bAsked;
}

void AAirBattle::PaintLand()
{
	// The ground's pictures (Battle/AirLand): the board's land and rivers, the month, true north on the board, the
	// target's town plan from the book (Content/Data/AirGround/towns.json; a town not in it is made up), the scene's
	// sun for the baked shadows. Painted on the painters' own threads (Battle/AirBands.h); the plain sheets stand until LayLand lays them.
	const FAirBattleState& S = *State;
	AirLand::Place P;
	P.AimX = S.Board.TargetX;
	P.AimY = S.Board.TargetY;
	P.NorthX = S.Board.NorthX;
	P.NorthY = S.Board.NorthY;
	P.Terrain = S.Board.Terrain.empty() ? std::string("plains") : S.Board.Terrain;
	P.Name = S.Board.PlaceName;
	P.Month = S.Board.Month + 1; // (the feed's months count from 0)
	GroundPlaceOf(GetWorld(), S, P.Latitude, P.Longitude); // (its climate: Battle/AirLandClimate; not known, northern Europe's)
	if (std::isfinite(P.Latitude) && std::isfinite(P.Longitude))
	{
		UE_LOG(LogTheater, Log, TEXT("Air battle ground: %s at %.2f, %.2f is painted as %s."), *AirParts::Wide(S.Board.PlaceName), P.Latitude, P.Longitude,
			*AirParts::Wide(AirLandClimate::Line(AirLandClimate::Choose(P.Latitude, P.Longitude, P.Month))));
	}
	P.Seed = S.Recording.Seed ? S.Recording.Seed : 238;
	// (the town on streets of its own, every block another: AIR-SCENE.md item 172. -TheaterAirOldTown: the rows of like
	// houses that ran on across a whole quarter, as before)
	P.bStreets = !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldTown"));
	// (the country as it lies, woods in stands and worked fields: AIR-SCENE.md item 174. -TheaterAirOldCountry: every field
	// and every wood one flat colour, as before)
	P.bCountry = !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldCountry"));
	// (craters torn each its own way: AIR-SCENE.md item 195. -TheaterAirOldCraters: every bomb the same dark spot in a ring)
	P.bCraters = !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldCraters"));
	if (OnHarbour())
	{
		// (item 216: its shore followed closely, its town behind the quay. No plan of the book's is laid on a bay that is
		// made up: the town goes by the port's name)
		P.Bay = 6000.0;
		P.Quay[0] = S.Board.Port.Quay[0];
		P.Quay[1] = S.Board.Port.Quay[1];
		P.Name = (S.Board.Port.Port.empty() ? S.Board.PlaceName : S.Board.Port.Port) + " harbor";
	}
	const FVector Sun = TowardSun();
	P.SunX = Sun.Y;
	P.SunY = Sun.X;
	P.SunZ = Sun.Z;
	P.Land = S.Board.Land;
	P.Rivers = S.Board.Rivers;
	FString Book;
	FFileHelper::LoadFileToString(Book, *(FPaths::ProjectContentDir() / TEXT("Data/AirGround/towns.json")));
	const std::string Plans = TCHAR_TO_UTF8(*Book);
	if (!S.Board.bNorthGiven)
	{
		UE_LOG(LogTheater, Log, TEXT("Air battle ground: the recording gives no true north (place.ground.north); the town plan is laid with north up the board."));
	}
	LandMade = MakeShared<FAirLandMade, ESPMode::ThreadSafe>();
	LandAsked = FPlatformTime::Seconds();
	// The paint's loops at the background's priority, so that they never stand before the frame's own jobs. Spread over
	// every core at the frame's priority, they did: the render thread waited behind them for its scene's own jobs, a
	// second at a time, until the paint was done (the Mac's hitch dump on 3e098f1f, 24 Nov 2026 23:44Z, hitch 7:
	// UpdatePrimitive's wait for its tasks 1005 ms, 8.9 s into the flyover, ending as the ground was painted). The same
	// ground, perhaps a little later. -TheaterAirLoudPaint: spread at the frame's priority, as before.
	const EParallelForFlags Loops = LoudPaint() ? EParallelForFlags::None : EParallelForFlags::BackgroundPriority;
	LandPainting = AirBands::Aside([Made = LandMade, P, Plans, Loops]()
	{
		const double Began = FPlatformTime::Seconds();
		Made->Painter = std::make_unique<AirLand::Painter>(P, Plans);
		Made->Frames = AirLand::Frames(P);
		Made->Levels.SetNum(static_cast<int32>(Made->Frames.size()));
		for (int32 K = 0; K < Made->Levels.Num(); ++K)
		{
			const AirLand::Frame& F = Made->Frames[static_cast<size_t>(K)];
			std::vector<uint8_t> Rgba(static_cast<size_t>(F.W) * F.H * 4);
			std::vector<float> Heights(static_cast<size_t>(F.W) * F.H);
			// (in small bands of rows, Battle/AirBands.h; the shadows when every row's heights are in)
			const AirLand::Painter& Painter = *Made->Painter;
			AirBands::Rows(F.H, AirBands::PaintEach, Loops, [&](int32 Row0, int32 Row1) { Painter.PaintRows(F, Row0, Row1, Rgba.data(), Heights.data()); });
			if (AirLand::Painter::Shades(F))
			{
				AirBands::Rows(F.H, AirBands::ShadeEach, Loops, [&](int32 Row0, int32 Row1) { Painter.ShadeRows(F, Row0, Row1, Rgba.data(), Heights.data()); });
			}
			TArray<FColor> Pixels;
			Pixels.SetNumUninitialized(F.W * F.H);
			for (int32 I = 0; I < Pixels.Num(); ++I)
			{
				const uint8_t* C = &Rgba[static_cast<size_t>(I) * 4];
				Pixels[I] = FColor(C[0], C[1], C[2], 255);
			}
			CampaignTextures::MakeLevels(F.W, F.H, Pixels, true, Made->Levels[K], true, AirBands::Spread());
		}
		Made->Seconds = FPlatformTime::Seconds() - Began;
	});
	// (a picture run waits for the ground, so that every picture has it)
	if (!ShotFolder.IsEmpty())
	{
		LandPainting.Wait();
		LandPainting = TFuture<void>();
		LayLand();
	}
}

void AAirBattle::LayLand()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_LayLand);
	if (!LandMade.IsValid() || !LandMade->Painter || LandMade->Levels.Num() != static_cast<int32>(LandMade->Frames.size()))
	{
		return;
	}
	FAirLandMade& Made = *LandMade;
	const FAirBattleState& S = *State;
	UMaterialInterface* Cloth = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Flag.M_Flag"));
	if (!Cloth)
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle ground: M_Flag is missing; the plain ground stays."));
		LandMade.Reset();
		return;
	}
	// (the cloth of a standard, its picture the ground, with no light of its own: lit by the sun as the land is)
	auto InkOf = [this, Cloth](UTexture2D* Picture)
	{
		UMaterialInstanceDynamic* Ink = UMaterialInstanceDynamic::Create(Cloth, this);
		Ink->SetTextureParameterValue(TEXT("Flag"), Picture);
		Ink->SetScalarParameterValue(TEXT("Glow"), 0.0f);
		Ink->SetScalarParameterValue(TEXT("Fade"), 0.0f);
		Ink->SetScalarParameterValue(TEXT("Drain"), 0.0f);
		Ink->SetScalarParameterValue(TEXT("Veiled"), 0.0f);
		Ink->SetScalarParameterValue(TEXT("Roughness"), 0.92f);
		LandInks.Add(Ink);
		return Ink;
	};
	const AirGround::BoardLand Heights(S.Board.Land);
	auto High = [&Heights](double X, double Y) { return Heights.IsEmpty() ? AirGround::BoardLand::LandHigh : Heights.At(X, Y); };
	auto Up = [](const TArray<FVector>& V, int32 A, int32 B, int32 C, TArray<int32>& Out)
	{
		const FVector Facing = (V[B] - V[C]) ^ (V[A] - V[C]);
		Out.Append(Facing.Z >= 0.0 ? TArray<int32>{ A, B, C } : TArray<int32>{ A, C, B });
	};
	const FVector Faces = LandNormal();
	auto Sheet = [this, &Faces](const FString& Name, const TArray<FVector>& Points, const TArray<int32>& Triangles, const TArray<FVector2D>& Uv,
	                            const TArray<FColor>& Colours, UMaterialInterface* Ink)
	{
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, *Name);
		Mesh->SetupAttachment(Root);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->RegisterComponent();
		TArray<FVector> Normals;
		Normals.Init(Faces, Points.Num());
		Mesh->CreateMeshSection(0, Points, Triangles, Normals, Uv, Colours, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, Ink);
		return Mesh;
	};
	TArray<TObjectPtr<UProceduralMeshComponent>> Laid;
	const bool bHarbour = OnHarbour();
	// Each picture a grid of flat cells (the coast's 2 m step kept at the cells' corners), less the cells a finer picture
	// covers: the pictures are laid out so that a finer one's edges fall on the coarser one's cells.
	const double Cells[3] = { 512.0, 2048.0, 8192.0 };
	for (int32 K = 0; K < Made.Levels.Num(); ++K)
	{
		const AirLand::Frame& F = Made.Frames[static_cast<size_t>(K)];
		// (read through the anisotropic filter: the ground is seen at a slant, and plain trilinear smeared it across the
		// view; build 1782's Mac stills, the aim-point flyover worst, its town at some 8 degrees)
		// (named where it is kept, and without a number: HomeLay's note in Battle/AirBattleHome.cpp)
		UTexture2D* Picture = CampaignTextures::CreateFromLevels(Made.Levels[K], false, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("AirLandPicture")), false, true);
		if (!Picture)
		{
			continue;
		}
		LandPictures.Add(Picture);
		const double Cell = Cells[FMath::Min(K, 2)];
		const int32 NX = FMath::Max(1, FMath::RoundToInt((F.X1() - F.X0) / Cell)), NY = FMath::Max(1, FMath::RoundToInt((F.Y1() - F.Y0) / Cell));
		TArray<FVector> V;
		TArray<FVector2D> Uv;
		TArray<FColor> Colours;
		const AirLand::Frame* Finer = K > 0 ? &Made.Frames[static_cast<size_t>(K - 1)] : nullptr;
		TArray<int32> T;
		if (bHarbour)
		{
			// (item 216: the land alone, its edge the shore's own line)
			const AirShore::Box Hole = Finer ? AirShore::Box{ Finer->X0, Finer->Y0, Finer->X1(), Finer->Y1() } : AirShore::Box();
			CutToCoast({ F.X0, F.Y0, F.X1(), F.Y1() }, Finer ? &Hole : nullptr, Cell, AirGround::BoardLand::LandHigh, V, T, Uv);
			Colours.Init(FColor::White, V.Num());
			Laid.Add(Sheet(FString::Printf(TEXT("AirLandSheet_%d"), K), V, T, Uv, Colours, InkOf(Picture)));
			continue;
		}
		for (int32 J = 0; J <= NY; ++J)
		{
			for (int32 I = 0; I <= NX; ++I)
			{
				const double X = F.X0 + (F.X1() - F.X0) * I / NX, Y = F.Y0 + (F.Y1() - F.Y0) * J / NY;
				V.Add(World(X, Y, High(X, Y)));
				Uv.Add(FVector2D((X - F.X0) / (F.X1() - F.X0), (F.Y1() - Y) / (F.Y1() - F.Y0)));
				Colours.Add(FColor::White);
			}
		}
		for (int32 J = 0; J < NY; ++J)
		{
			for (int32 I = 0; I < NX; ++I)
			{
				const double CX = F.X0 + (F.X1() - F.X0) * (I + 0.5) / NX, CY = F.Y0 + (F.Y1() - F.Y0) * (J + 0.5) / NY;
				if (Finer && Finer->Holds(CX, CY))
				{
					continue;
				}
				const int32 A = J * (NX + 1) + I;
				Up(V, A, A + 1, A + NX + 2, T);
				Up(V, A, A + NX + 2, A + NX + 1, T);
			}
		}
		Laid.Add(Sheet(FString::Printf(TEXT("AirLandSheet_%d"), K), V, T, Uv, Colours, InkOf(Picture)));
	}
	// Past the far picture to the sea sheet's rim: the colour of the far picture's edge, carried out (each point of the
	// edge the mean of the texels by it, the rim the mean of its whole side), on a picture of plain white.
	if (!bHarbour && Made.Levels.Num() == 3 && LandPictures.Num() == 3)
	{
		const AirLand::Frame& F = Made.Frames[2];
		const TArray<FColor>& Px = Made.Levels[2].Each[0];
		auto Linear = [](uint8 C) { const double V = C / 255.0; return V <= 0.04045 ? V / 12.92 : FMath::Pow((V + 0.055) / 1.055, 2.4); };
		// (the mean of a box of texels, as linear light, by the pixel's column and row)
		auto Mean = [&](int32 I0, int32 J0, int32 I1, int32 J1, double Out[3])
		{
			Out[0] = Out[1] = Out[2] = 0.0;
			int32 N = 0;
			for (int32 J = FMath::Max(0, J0); J <= FMath::Min(F.H - 1, J1); ++J)
			{
				for (int32 I = FMath::Max(0, I0); I <= FMath::Min(F.W - 1, I1); ++I)
				{
					const FColor& C = Px[J * F.W + I];
					Out[0] += Linear(C.R);
					Out[1] += Linear(C.G);
					Out[2] += Linear(C.B);
					++N;
				}
			}
			for (int32 C = 0; C < 3; ++C)
			{
				Out[C] /= FMath::Max(1, N);
			}
		};
		auto Colour = [](const double L[3]) { return FColor(static_cast<uint8>(FMath::Clamp(L[0] * 255.0 + 0.5, 0.0, 255.0)), static_cast<uint8>(FMath::Clamp(L[1] * 255.0 + 0.5, 0.0, 255.0)), static_cast<uint8>(FMath::Clamp(L[2] * 255.0 + 0.5, 0.0, 255.0)), 255); };
		TArray<FColor> White;
		White.Init(FColor::White, 16);
		UTexture2D* Plain = CampaignTextures::Create(4, 4, White, true, false, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("AirLandPlain")));
		const double Rim = 300000.0;
		const int32 Steps = 24;
		TArray<FVector> V;
		TArray<FVector2D> Uv;
		TArray<FColor> Colours;
		TArray<int32> T;
		// (the four sides, each from its corner to the next going round: its points along the edge, and out at the rim)
		const double Corners[5][2] = { { F.X0, F.Y0 }, { F.X1(), F.Y0 }, { F.X1(), F.Y1() }, { F.X0, F.Y1() }, { F.X0, F.Y0 } };
		const double MX = (F.X0 + F.X1()) * 0.5, MY = (F.Y0 + F.Y1()) * 0.5;
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const double AX = Corners[Side][0], AY = Corners[Side][1], BX = Corners[Side + 1][0], BY = Corners[Side + 1][1];
			double Whole[3];
			auto TexelOf = [&F](double X, double Y, int32& I, int32& J) { I = FMath::Clamp(static_cast<int32>((X - F.X0) / F.Step), 0, F.W - 1); J = FMath::Clamp(static_cast<int32>((F.Y1() - Y) / F.Step), 0, F.H - 1); };
			{
				int32 IA, JA, IB, JB;
				TexelOf(AX, AY, IA, JA);
				TexelOf(BX, BY, IB, JB);
				Mean(FMath::Min(IA, IB) - 8, FMath::Min(JA, JB) - 8, FMath::Max(IA, IB) + 8, FMath::Max(JA, JB) + 8, Whole);
			}
			const int32 First = V.Num();
			for (int32 Q = 0; Q <= Steps; ++Q)
			{
				const double X = AX + (BX - AX) * Q / Steps, Y = AY + (BY - AY) * Q / Steps;
				int32 I, J;
				TexelOf(X, Y, I, J);
				double Near[3];
				Mean(I - 24, J - 24, I + 24, J + 24, Near);
				V.Add(World(X, Y, High(X, Y)));
				Uv.Add(FVector2D(0.5, 0.5));
				Colours.Add(Colour(Near));
				// (out from the picture's middle through the edge's point, to the rim's square)
				const double DX = X - MX, DY = Y - MY;
				const double Reach = Rim / FMath::Max(FMath::Abs(DX), FMath::Abs(DY));
				V.Add(World(MX + DX * Reach, MY + DY * Reach, 0.0));
				Uv.Add(FVector2D(0.5, 0.5));
				Colours.Add(Colour(Whole));
			}
			for (int32 Q = 0; Q < Steps; ++Q)
			{
				const int32 A = First + Q * 2;
				Up(V, A, A + 2, A + 3, T);
				Up(V, A, A + 3, A + 1, T);
			}
		}
		if (Plain)
		{
			LandPictures.Add(Plain);
			Laid.Add(Sheet(TEXT("AirLandRim"), V, T, Uv, Colours, InkOf(Plain)));
		}
	}
	// The plain sheets out of sight; the pictures' in their place. (A harbour's stay: its shore, and the land past the pictures)
	for (UProceduralMeshComponent* Old : Ground)
	{
		if (Old && !bHarbour)
		{
			Old->SetVisibility(false);
		}
	}
	Ground.Append(Laid);
	UE_LOG(LogTheater, Display, TEXT("Air battle ground: the country gets %.2f of the sun's light, %.2f lying flat under a sun %.0f degrees up; its sheets lean %.0f degrees to it (-TheaterAirOldGroundLight lays them flat)."),
		GetActorTransform().TransformVectorNoScale(Faces) | TowardSun(), TowardSun().Z, FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(TowardSun().Z, -1.0, 1.0))),
		FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Faces.Z, -1.0, 1.0))));
	const AirLand::Tally& Count = Made.Painter->Laid();
	UE_LOG(LogTheater, Log, TEXT("Air battle ground: %s (plan %s), %d villages, %d country roads, %d bridges, %d spires%s; painted aside in %.2f s (%s), laid %.2f s after it was asked for."),
		*AirParts::Wide(S.Board.PlaceName), *AirParts::Wide(Count.Plan), Count.Villages, Count.Links, Count.Bridges, Count.Spires, Count.bCoast ? TEXT(", the coast") : TEXT(""),
		Made.Seconds, LoudPaint() ? TEXT("its loops at the frame's priority: -TheaterAirLoudPaint")
			: AirBands::OwnHands() ? TEXT("on threads of its own") : TEXT("its loops at the background's priority"),
		FPlatformTime::Seconds() - LandAsked);
	if (Count.Blocks > 0)
	{
		UE_LOG(LogTheater, Log, TEXT("Air battle ground: the town has streets of its own: %d blocks, %d squares, %d schools, %d works among them (-TheaterAirOldTown: the older rows)."),
			Count.Blocks, Count.Squares, Count.Schools, Count.Factories);
	}
	else
	{
		UE_LOG(LogTheater, Log, TEXT("Air battle ground: the town in its older rows, or none (-TheaterAirOldTown, or a place without a town)."));
	}
	UE_LOG(LogTheater, Log, TEXT("Air battle ground: the country %s (-TheaterAirOldCountry: the older fields and woods)."),
		Count.bCountry ? TEXT("as it lies, woods in stands, worked fields, hedges, farms and river meadows") : TEXT("in its older flat fields and woods"));
	UE_LOG(LogTheater, Log, TEXT("Air battle ground: bomb craters %s (-TheaterAirOldCraters: the older spots)."),
		FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldCraters")) ? TEXT("all the same dark spot") : TEXT("each torn its own way"));
	// (the pictures are on the drawing thread now: the copies here are let go, all but the near picture's own texels
	// and the painter, for the craters)
	if (Made.Levels.Num() > 0 && Made.Levels[0].Each.Num() > 0 && LandPictures.Num() > 0)
	{
		LandNear = MoveTemp(Made.Levels[0].Each[0]);
	}
	Made.Levels.Empty();
}

FString AAirBattle::BombGround(double X, double Y) const
{
	// (no painted country, a stage's own ground, or still being painted: earth, as every bomb was)
	if (LandPictures.Num() == 0 || !LandMade.IsValid() || !LandMade->Painter || (Stage && Stage->HasGround()))
	{
		return TEXT("earth");
	}
	return UTF8_TO_TCHAR(AirLand::BurstsOn(LandMade->Painter->What(X, Y)));
}

void AAirBattle::ScarLand(double X, double Y, double Kilograms)
{
	// (the pictures first: while the ground is still being painted, that is writing the painter and the frames)
	if (LandPictures.Num() == 0 || !LandMade.IsValid() || !LandMade->Painter || LandMade->Frames.empty())
	{
		return;
	}
	const AirLand::Frame& F = LandMade->Frames[0];
	if (!F.Holds(X, Y) || LandNear.Num() != F.W * F.H)
	{
		return;
	}
	int Box[4] = { 1, 0, 0, 0 };
	LandMade->Painter->Scar(F, X, Y, Kilograms, reinterpret_cast<uint8_t*>(LandNear.GetData()), true, Box);
	if (Box[0] <= Box[2] && Box[1] <= Box[3])
	{
		// (the picture and its three smaller copies, down to 64 m a pixel: above that a crater is lost in its pixel)
		CampaignTextures::UpdateBoxAll(LandPictures[0], LandNear, Box[0], Box[1], Box[2], Box[3], 3);
	}
	TownScar(X, Y, Kilograms); // (the row "flySharpTown": the same on the finer picture over it; off, nothing)
}

void AAirBattle::HideTheTable()
{
	// The table and its armies are put out of sight; the air and the light are the battle's, by day. What the table
	// had is kept first, and put back by ShowTheTable (the pre-check, 06:08Z: the lamp's turn and strength and the
	// haze stayed the battle's after CONTINUE, since the room sets some of them only once).
	if (bTableHidden)
	{
		return;
	}
	bTableHidden = true;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (ACampaignMapActor* Map = Cast<ACampaignMapActor>(*It))
		{
			Table = Map;
			AirParts::PutAway(Map, true);
		}
		if (It->IsA<ACampaignMapActor>() || It->IsA<AArmyPiece>())
		{
			if (It->IsA<AArmyPiece>() && !It->IsHidden())
			{
				KeptPieces.Add(*It);
			}
			It->SetActorHiddenInGame(true);
		}
		if (ACampaignEnvironment* Environment = Cast<ACampaignEnvironment>(*It))
		{
			KeptRooms.Add(Environment);
			Environment->SetActorTickEnabled(false);
			// Haze from 2 km (the art director, 19 November 04:40Z): a clear sky over the sea, the far formations soft.
			TArray<UExponentialHeightFogComponent*> Fogs;
			Environment->GetComponents(Fogs);
			for (UExponentialHeightFogComponent* Fog : Fogs)
			{
				FKeptHaze& Kept = KeptHazes.AddDefaulted_GetRef();
				Kept.Haze = Fog;
				Kept.Start = Fog->StartDistance;
				Kept.Density = Fog->FogDensity;
				Kept.Falloff = Fog->FogHeightFalloff;
				Kept.MostOpacity = Fog->FogMaxOpacity;
				Kept.Colour = AirParts::HazeColour(Fog, FLinearColor(0.80f, 0.84f, 0.88f));
				// (thick low down and thin high up: looking down from bomber height the sea stays dark under the bright
				// cloud floor, the art director's 19 November 12:59Z; the horizon and the low air far off soft. The sky's
				// pictures, Tools/air_show/air_sky_picture.cpp, take the same numbers; in the game the battle look then
				// sets its own haze from these, CampaignBattleLook.cpp's AirHaze, which the pictures do not take)
				Fog->SetStartDistance(2000.0f * static_cast<float>(UnitsPerMetre));
				Fog->SetFogDensity(0.00045f);
				Fog->SetFogHeightFalloff(0.006f);
				Fog->SetFogMaxOpacity(0.8f);
				// (the 3D builder, 19 November 2026: the art director's ruling on the haze, thin under the eye. Over land
				// with no stage, a haze that thickens with distance: about her h1 over the near 10 km, so the town stays
				// darker than the fields, and her h2.5 by 25 to 30 km, the far ground pale blue-grey and meeting the sky
				// with no edge; from 7.5 km, 2.6 times as thick, by the haze's own reckoning as the ground's pictures
				// take it, Tools/air_show/air_land_picture.cpp. The art director, 20 November 20:09Z, round 18d)
				// (Over the sea it began 15 km off at twice as thick, and from bomber height it hid the sea from 15 or
				// 20 km on, the top 40% of the picture a white wall. From 30 km at 1.2 times, the sea's own face reads
				// out to 35 or 40 km, about a quarter of the way down from the horizon, and the haze still closes well
				// short of the sea's edge, 200 km off; the art director on the Mac's release 2 check, 19:32Z)
				const bool bOverLand = State.IsValid() && State->Board.Painted();
				Fog->SetFogInscatteringColor(bOverLand ? AirParts::AirHazeInk : AirParts::SeaHazeInk());
				BattleLook::AirHaze(*Fog, UnitsPerMetre, bOverLand ? 7500.0 : 30000.0, bOverLand ? 2.6 : 1.2);
			}
			// The lamps: the key turned to the battle's sun, every lamp at its day strength and white (a battle opened
			// in the table's night kept the moon's), the sky's light the day's.
			TArray<UDirectionalLightComponent*> Lights;
			Environment->GetComponents(Lights);
			UDirectionalLightComponent* Key = nullptr;
			for (UDirectionalLightComponent* Light : Lights)
			{
				FKeptLamp& Kept = KeptLamps.AddDefaulted_GetRef();
				Kept.Lamp = Light;
				Kept.Rotation = Light->GetRelativeRotation();
				Kept.Intensity = Light->Intensity;
				Kept.Colour = Light->GetLightColor();
				Kept.Temperature = Light->Temperature;
				Kept.SourceAngle = Light->LightSourceAngle;
				Kept.SunDisc = Light->AtmosphereSunDiskColorScale;
				Kept.bAirByHeight = Light->bPerPixelAtmosphereTransmittance != 0;
				Kept.LightFunction = Light->LightFunctionMaterial;
				Kept.LightFunctionFade = Light->LightFunctionFadeDistance;
				Kept.LightFunctionDisabled = Light->DisabledBrightness;
				if (Light->GetFName() == TEXT("KeyLight") || (!Key && Lights.Num() == 1))
				{
					Key = Light;
				}
			}
			if (!Key)
			{
				for (UDirectionalLightComponent* Light : Lights)
				{
					if (!Key || Light->Intensity > Key->Intensity)
					{
						Key = Light;
					}
				}
			}
			if (Key)
			{
				BattleKey = Key;
				const FVector Sun = TowardSun();
				Key->SetWorldRotation((-Sun).Rotation());
				// (the 3D builder, 19 November 2026: a sky behind the battle, lit by its sun; taken away in ShowTheTable)
				BattleLook::AirSkyBegin(*this, Key);
				TheSun(*Key);
				NightSky(*Key); // (a raid by night: the sky dark, the stars and the moon; by day, nothing)
			}
			TArray<USkyLightComponent*> Skies;
			Environment->GetComponents(Skies);
			for (USkyLightComponent* Sky : Skies)
			{
				FKeptSky& Kept = KeptSkies.AddDefaulted_GetRef();
				Kept.Sky = Sky;
				Kept.Intensity = Sky->Intensity;
				Kept.Colour = Sky->GetLightColor();
				Kept.bLowerBlack = Sky->bLowerHemisphereIsBlack;
				Kept.LowerColour = Sky->LowerHemisphereColor;
			}
		}
	}
	LightTheBattle();
}

void AAirBattle::TheSun(UDirectionalLightComponent& Key)
{
	// The sun a hard small disc (the art director on build 1750's Midway 05, 19 November 2026: a core of 25 pixels
	// or less, the glow back to the sky's colour within about 150). The table's lamp is a sun a degree and a half
	// wide, kept soft for the table's shadows, and the sky drew all of its light into that disc: some two thousand
	// times the picture's white, which the picture's bloom spread into a glow 700 pixels wide. The bloom spreads a
	// share of what the disc holds, however wide the disc is drawn, so here the disc holds six thousandths of it
	// (still near a hundred times the white, so a hard white disc, its glow under a hundredth of the white 150 pixels
	// out) and is drawn the true sun's half degree wide (eleven pixels across the middle of the close camera's 62
	// degrees). And the air's haze throws the sun's light forward at 0.75: the engine's 0.8 made a bright ring some
	// twelve degrees wide round the sun (before the disc held its six thousandths), and at a half the glow spread so
	// broad that, with the sun just out of the picture, it washed half the sky white (the art director on build 1760's
	// Midway 05: real haze is 0.75 to 0.8, which keeps the bright patch round the sun and the rest of the sky its
	// blue-grey). Game-wide curve and bloom stay as they are.
	// "-TheaterSun=0.53,0.006,0.75" (the disc's width in degrees, the share of the light it holds, how steeply forward
	// the haze throws the sun's light); each one given takes the place of its number here.
	double DiscWide = 0.53, DiscShare = 0.006, HazeForward = 0.75;
	FString SunAsked;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterSun="), SunAsked, false))
	{
		TArray<FString> Parts;
		SunAsked.ParseIntoArray(Parts, TEXT(","), false);
		double* const Into[] = { &DiscWide, &DiscShare, &HazeForward };
		for (int32 K = 0; K < Parts.Num() && K < 3; ++K)
		{
			if (!Parts[K].TrimStartAndEnd().IsEmpty())
			{
				*Into[K] = FCString::Atod(*Parts[K]);
			}
		}
	}
	DiscWide = FMath::Clamp(DiscWide, 0.1, 5.0);
	DiscShare = FMath::Clamp(DiscShare, 0.0, 1.0);
	HazeForward = FMath::Clamp(HazeForward, 0.0, 0.999);
	Key.LightSourceAngle = static_cast<float>(DiscWide);
	Key.AtmosphereSunDiskColorScale = FLinearColor(static_cast<float>(DiscShare), static_cast<float>(DiscShare), static_cast<float>(DiscShare));
	// The sun's light through the air above each point, not through the whole of it as at sea level. The engine gives
	// every surface the sun as it reaches the ground, and at Bremen's 13 degrees that light has crossed some four
	// thicknesses of the air and the ozone over it: about 1.45 as much red as green and 0.6 as much blue, which turned
	// the B-17's olive drab (hue 63) to a tan of hue 40 in sun while its white star, near the top of the scale, hid
	// the cast (the art director on the Mac's release 2 film, 19:32Z; the paint itself is hue-neutral, M_MapSurface).
	// A bomber 7.5 km up has about four tenths of the air over it: some 1.25 red to green and 0.9 blue. The ground and
	// the sea, at the bottom of the air, keep the light they had. "-TheaterAirByHeight=0" lights all as before.
	static const bool bAirByHeight = []
	{
		int32 Asked = 1;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterAirByHeight="), Asked);
		return Asked != 0;
	}();
	Key.bPerPixelAtmosphereTransmittance = bAirByHeight;
	Key.MarkRenderStateDirty();
	// (The battle's sky is the battle look's, made on this actor in AirSkyBegin and taken away with it.)
	TArray<USkyAtmosphereComponent*> Atmospheres;
	GetComponents(Atmospheres);
	// (and over the sea the air's dust thinner, a clear trade-wind day's: the battle look's white dust, the same over
	// the sea as over Bremen's land, made the horizon read (215,218,225), "only +10 blue", where pale blue is about
	// (196,212,230), the art director on 2b177386's frames, 22 November 04:16Z. "-TheaterSeaDust=0.6" tries another
	// share; once to each sky the battle look makes, by its tag)
	double SeaDust = 0.6;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaDust="), SeaDust);
	SeaDust = FMath::Clamp(SeaDust, 0.0, 2.0);
	const bool bSkyOverSea = !(State.IsValid() && State->Board.Painted());
	static const FName SeaDustTag(TEXT("TheaterSeaDust"));
	for (USkyAtmosphereComponent* Atmosphere : Atmospheres)
	{
		Atmosphere->SetMieAnisotropy(static_cast<float>(HazeForward));
		if (bSkyOverSea && !Atmosphere->ComponentTags.Contains(SeaDustTag))
		{
			Atmosphere->ComponentTags.Add(SeaDustTag);
			Atmosphere->SetMieScatteringScale(Atmosphere->MieScatteringScale * static_cast<float>(SeaDust));
		}
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: the sun a disc %.2f degrees wide holding %.4f of its light, the haze throwing it forward at %.2f (%d skies); its light through the air %s; the air's dust %s"),
		DiscWide, DiscShare, HazeForward, Atmospheres.Num(), bAirByHeight ? TEXT("over each point") : TEXT("as at sea level"),
		bSkyOverSea ? *FString::Printf(TEXT("%.2f of the battle look's over the sea"), SeaDust) : TEXT("the battle look's over the land"));
}

bool AAirBattle::SkyEveryStep()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterAirSkyRecapture"));
	return bAsked;
}

void AAirBattle::SkyLowerOnce()
{
	// The sky light's lower half (the light thrown up from under the eye) laid once for the whole raid, here inside
	// the press's own long frame, for the bounce under the raid's first eye. A capture of the sky light holds the draw
	// thread 0.65 to 0.9 s on the Mac (the 1.5 launch candidate's cold Rhineland raid: three captures in its first 9 s,
	// at the press, over the cumulus tops and at the cut to the target, and a draw stall of 0.8 to 0.9 s after each,
	// the game thread idle; a second raid in the same session the same). So the capture is run now and waited for,
	// and the opening card holds a moment longer instead of the first seconds of flight freezing. After this the
	// light from below moves the UnderLight alone, which has carried the bellies since 22 November.
	// "-TheaterAirSkyRecapture": the old way, a capture at every step of 0.08 and none waited for here.
	// "-TheaterAirSkyNoCapture": no capture at all this raid, the sky light's lower half left as the table's (to weigh
	// the look against the press's wait on the Mac).
	if (SkyEveryStep() || bSkyLowerLaid)
	{
		return;
	}
	bSkyLowerLaid = true;
	static const bool bNone = FParse::Param(FCommandLine::Get(), TEXT("TheaterAirSkyNoCapture"));
	if (bNone)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the sky light's lower half left as the table's, no capture this raid (-TheaterAirSkyNoCapture); the light from below moves only the lamp under the aircraft."));
		return;
	}
	if (Eye)
	{
		WeatherAt(Eye->GetActorLocation());
	}
	const float B = static_cast<float>(WeatherBounce);
	int32 Laid = 0;
	for (const FKeptSky& Kept : KeptSkies)
	{
		if (USkyLightComponent* Sky = Kept.Sky.Get())
		{
			Sky->bLowerHemisphereIsBlack = true;
			Sky->SetLowerHemisphereColor(FLinearColor(0.82f * B, 0.84f * B, 0.88f * B, 1.0f));
			Sky->RecaptureSky();
			++Laid;
		}
	}
	BounceShown = WeatherBounce;
	double Waited = 0.0;
	if (Laid > 0 && GetWorld())
	{
		const double Began = FPlatformTime::Seconds();
		USkyLightComponent::UpdateSkyCaptureContents(GetWorld());
		FlushRenderingCommands();
		Waited = 1000.0 * (FPlatformTime::Seconds() - Began);
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: the sky light's lower half laid once, at the press, for the first eye's light from below %.2f (%d skies); its capture waited for in %.0f ms inside the press. After this the light from below moves only the lamp under the aircraft (-TheaterAirSkyRecapture captures the sky again at every step of 0.08)."),
		B, Laid, Waited);
}

void AAirBattle::LightTheBattle()
{
	// The battle's day: every lamp white, the key (turned to the battle's sun) at the table's day strength and warmth
	// and the others at the fill's, the sky's light the day's; both as the day's weather has them where the eye is. Said again every frame where anything differs: the room
	// can still light itself for the hour under the battle (a showpiece's picture retaken, a portrait, an answer
	// changing the season), and the battle's light must stand (the review, 06:50Z).
	// (a raid by night: the same lamps at the night's shares of the day's, the key the moon's colour; by day all 1)
	const bool bNightLit = State.IsValid() && State->bNightLit;
	const AirNight::Rig Rig = bNightLit ? State->NightRig : AirNight::Rig();
	const float KeyKelvin = bNightLit ? static_cast<float>(Rig.Kelvin) : KeyWarmth;
	for (const FKeptLamp& Kept : KeptLamps)
	{
		UDirectionalLightComponent* Light = Kept.Lamp.Get();
		if (!Light)
		{
			continue;
		}
		const bool bKey = Light == BattleKey.Get();
		// (the day's weather where the eye is: under a deck the sun's light falls with its cover, WeatherAt)
		const float Want = bKey ? 7.0f * static_cast<float>(WeatherSun) * static_cast<float>(Rig.Key) : 0.75f * static_cast<float>(Rig.Fill);
		if (!Light->GetLightColor().Equals(FLinearColor::White, 0.002f))
		{
			Light->SetLightColor(FLinearColor::White);
		}
		if (!FMath::IsNearlyEqual(Light->Intensity, Want, 0.001f))
		{
			Light->SetIntensity(Want);
		}
		// (over land with no stage the sun white, 6,500 K, and the sky's air alone warming it by its height: the table's
		// 4,900 K (red over blue 1.64), the grade's gain (1.24) and the air's own reddening at a low sun (1.2 to 1.3)
		// multiplied to 2.5 and turned Bremen's grey-olive winter fields desert tan (the art director on the film of build
		// 1786, 23:27Z: sat 0.40, blue under red by 43; the ground thread's trace, 23:22Z). "-TheaterKeyWarmth=6500"
		// sets the key's temperature for any battle; KeyWarmth, set as the battle opens)
		if (bKey && !FMath::IsNearlyEqual(Light->Temperature, KeyKelvin, 1.0f))
		{
			Light->SetTemperature(KeyKelvin);
		}
	}
	for (const FKeptSky& Kept : KeptSkies)
	{
		USkyLightComponent* Sky = Kept.Sky.Get();
		if (!Sky)
		{
			continue;
		}
		if (!Sky->GetLightColor().Equals(FLinearColor::White, 0.002f))
		{
			Sky->SetLightColor(FLinearColor::White);
		}
		const float SkyWant = 0.72f * static_cast<float>(WeatherSky) * static_cast<float>(Rig.Sky);
		if (!FMath::IsNearlyEqual(Sky->Intensity, SkyWant, 0.001f))
		{
			Sky->SetIntensity(SkyWant);
		}
		// (the light from below, moved only when it has moved enough to see: each change has the sky light captured
		// again, so in steps of 0.08, about seven captures in a climb through an overcast's tops; the pre-check, 00:55Z.
		// Only under "-TheaterAirSkyRecapture" now: each capture held the Mac's draw thread 0.65 to 0.9 s, raid after
		// raid. Without it the lower half is laid once, inside the press, by SkyLowerOnce, and the light from below
		// moves the UnderLight alone; the 1.5 launch candidate's cold Rhineland raid, 24 November)
		if (SkyEveryStep() && FMath::Abs(WeatherBounce - BounceShown) > 0.08)
		{
			const float B = static_cast<float>(WeatherBounce);
			Sky->bLowerHemisphereIsBlack = true;
			Sky->SetLowerHemisphereColor(FLinearColor(0.82f * B, 0.84f * B, 0.88f * B, 1.0f));
			Sky->RecaptureSky();
		}
	}
	if (FMath::Abs(WeatherBounce - BounceShown) > 0.08)
	{
		BounceShown = WeatherBounce;
	}
	// The light thrown up on the aircraft (UnderLight): over the sea under the cloud (WeatherBounce at its least, 0.06)
	// 0.23 of a blue-grey, the bellies 40 to 60; over a whole sunlit deck (Bremen's, about 0.77) 0.67 of a near white,
	// 80 to 110; between, by how much of the view down is sunlit cloud. Over land with no stage a grey-green. None by
	// night. Measured against the key's 7 on a sunlit side: the art director's targets on a1acb552's frames.
	static const float UnderScale = []
	{
		float Asked = 1.0f;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterUnderLight="), Asked);
		return FMath::Clamp(Asked, 0.0f, 4.0f);
	}();
	if (!UnderLight && bTableHidden && UnderScale > 0.0f && Root)
	{
		UDirectionalLightComponent* Made = NewObject<UDirectionalLightComponent>(this, TEXT("UnderLight"));
		Made->SetupAttachment(Root);
		Made->SetMobility(EComponentMobility::Movable);
		Made->SetCastShadows(false);
		Made->SetAtmosphereSunLight(false);
		Made->bAffectTranslucentLighting = false;
		Made->SetSpecularScale(0.0f);
		Made->SetVolumetricScatteringIntensity(0.0f);
		// (the aircraft only: the sea, the ground, the ships and the smoke keep their own light)
		Made->LightingChannels.bChannel0 = false;
		Made->LightingChannels.bChannel1 = true;
		Made->SetIntensity(0.0f);
		Made->RegisterComponent();
		// (shining straight up: it lights only faces turned down)
		Made->SetWorldRotation(FRotator(90.0, 0.0, 0.0));
		UnderLight = Made;
	}
	if (UDirectionalLightComponent* Under = UnderLight.Get())
	{
		const bool bNight = State.IsValid() && State->Board.bNight;
		const bool bOverLand = State.IsValid() && State->Board.Painted();
		const double Cloud = FMath::Clamp((WeatherBounce - 0.06) / 0.71, 0.0, 1.0);
		const FLinearColor Low = bOverLand ? FLinearColor(0.80f, 0.84f, 0.74f) : FLinearColor(0.62f, 0.80f, 1.0f);
		const FLinearColor Colour = FMath::Lerp(Low, FLinearColor(0.95f, 0.97f, 1.0f), static_cast<float>(Cloud));
		// (the row flySkyFill: its light is in the fill, SkyFillSet below, so the lamp is dark: never both)
		const bool bLampInFill = State.IsValid() && State->SkyFillOn == 1 && bPlaneInksAir;
		const float Want = bNight || bLampInFill ? 0.0f : UnderScale * static_cast<float>(0.23 + 0.62 * FMath::Max(0.0, WeatherBounce - 0.06));
		if (!FMath::IsNearlyEqual(Under->Intensity, Want, 0.005f))
		{
			Under->SetIntensity(Want);
		}
		if (!Under->GetLightColor().Equals(Colour, 0.004f))
		{
			Under->SetLightColor(Colour);
		}
		if (UnderLogged < 0.0f || FMath::Abs(Want - UnderLogged) > 0.05f)
		{
			UnderLogged = Want;
			UE_LOG(LogTheater, Display, TEXT("Air battle: the light from below %.2f, (%.2f,%.2f,%.2f), over %s (the view down %.2f bright)."),
				Want, Colour.R, Colour.G, Colour.B, bOverLand ? TEXT("land") : TEXT("sea or stage"), WeatherBounce);
		}
	}
	SkyFillSet(UnderScale); // (the row flySkyFill: nothing with it off)
	GlassLightSet(UnderScale); // (the row flyGlass: nothing with it off)
	HullLightSet(UnderScale); // (the row flyB17New, her own glass: nothing with it off)
}

void AAirBattle::KeepTheTableHidden()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_KeepTheTableHidden);
	// (the campaign's controller still ticks under the battle, before it: when the province under the pointer changes,
	// the map unfolds its crowds and stands every piece not folded into one, at the world's origin where the battle
	// stands. Until the map's put-away hook lines are in, each such piece is put away again before the frame is drawn)
	if (!bTableHidden)
	{
		return;
	}
	for (TActorIterator<AArmyPiece> It(GetWorld()); It; ++It)
	{
		if (!It->IsHidden())
		{
			It->SetActorHiddenInGame(true);
		}
	}
	if (Table.IsValid() && !Table->IsHidden())
	{
		Table->SetActorHiddenInGame(true);
	}
	LightTheBattle();
}

void AAirBattle::ShowTheTable()
{
	// The table as it was: its haze, its lamps, its own tick, and its pieces stood again with the crowds folded up.
	if (!bTableHidden)
	{
		return;
	}
	bTableHidden = false;
	for (const FKeptHaze& Kept : KeptHazes)
	{
		if (UExponentialHeightFogComponent* Fog = Kept.Haze.Get())
		{
			Fog->SetStartDistance(Kept.Start);
			Fog->SetFogDensity(Kept.Density);
			Fog->SetFogHeightFalloff(Kept.Falloff);
			Fog->SetFogMaxOpacity(Kept.MostOpacity);
			Fog->SetFogInscatteringColor(Kept.Colour);
		}
	}
	BattleLook::AirSkyEnd(); // (the 3D builder, 19 November 2026: the battle's sky goes with the battle)
	if (UnderLight)
	{
		UnderLight->DestroyComponent();
		UnderLight = nullptr;
		UnderLogged = -1.0f;
	}
	for (const FKeptLamp& Kept : KeptLamps)
	{
		if (UDirectionalLightComponent* Light = Kept.Lamp.Get())
		{
			Light->SetRelativeRotation(Kept.Rotation);
			Light->SetIntensity(Kept.Intensity);
			Light->SetLightColor(Kept.Colour);
			if (!FMath::IsNearlyEqual(Light->Temperature, Kept.Temperature, 1.0f))
			{
				Light->SetTemperature(Kept.Temperature);
			}
			if (Light->LightFunctionMaterial != Kept.LightFunction.Get())
			{
				// (the deck's shade goes with the battle)
				Light->SetLightFunctionMaterial(Kept.LightFunction.Get());
				Light->SetLightFunctionFadeDistance(Kept.LightFunctionFade);
				Light->SetLightFunctionDisabledBrightness(Kept.LightFunctionDisabled);
			}
			if (!FMath::IsNearlyEqual(Light->LightSourceAngle, Kept.SourceAngle) || !Light->AtmosphereSunDiskColorScale.Equals(Kept.SunDisc)
				|| (Light->bPerPixelAtmosphereTransmittance != 0) != Kept.bAirByHeight)
			{
				Light->LightSourceAngle = Kept.SourceAngle;
				Light->AtmosphereSunDiskColorScale = Kept.SunDisc;
				Light->bPerPixelAtmosphereTransmittance = Kept.bAirByHeight;
				Light->MarkRenderStateDirty();
			}
		}
	}
	for (const FKeptSky& Kept : KeptSkies)
	{
		if (USkyLightComponent* Sky = Kept.Sky.Get())
		{
			Sky->SetIntensity(Kept.Intensity);
			Sky->SetLightColor(Kept.Colour);
			if (Sky->bLowerHemisphereIsBlack != Kept.bLowerBlack || !Sky->LowerHemisphereColor.Equals(Kept.LowerColour))
			{
				Sky->bLowerHemisphereIsBlack = Kept.bLowerBlack;
				Sky->SetLowerHemisphereColor(Kept.LowerColour);
				Sky->RecaptureSky();
			}
		}
	}
	for (const TWeakObjectPtr<ACampaignEnvironment>& Room : KeptRooms)
	{
		if (Room.IsValid())
		{
			Room->SetActorTickEnabled(true);
		}
	}
	if (ACampaignMapActor* Map = Table.Get())
	{
		Map->SetActorHiddenInGame(false);
		// (the map's own way of standing its pieces again, which folds the crowds up: its put-away where the hook lines
		// are in, else its bare-ground switch off and on)
		if (!AirParts::PutAway(Map, false))
		{
			Map->SetPiecesShown(false);
			Map->SetPiecesShown(true);
		}
	}
	else
	{
		for (const TWeakObjectPtr<AActor>& Piece : KeptPieces)
		{
			if (Piece.IsValid())
			{
				Piece->SetActorHiddenInGame(false);
			}
		}
	}
	BattleKey.Reset();
	KeptHazes.Reset();
	KeptLamps.Reset();
	KeptSkies.Reset();
	KeptRooms.Reset();
	KeptPieces.Reset();
}

void AAirBattle::LaySky()
{
	// The day's clouds (AirSky, the art director's sky at bomber height): laid once on a square that repeats round the
	// eye, so there are clouds wherever the fight goes, lifted over the stage's hills where they are drawn; once they
	// are drawn, the flight core is told where the deck is, so that falls begun above it pass out of sight in it (where
	// a tile of it is drawn, and nowhere else: with no clouds drawn, every fall goes on down).
	SkyFinish(false); // (a turn painted aside reads the field laid again here)
	FAirBattleState& S = *State;
	S.Show.CloudTop = 0.0;
	S.Show.DeckAt = nullptr;
	S.Show.DeckReach = 0.0;
	const FVector Sun = TowardSun();
	S.SkyPlace.Sun = AirSky::Vec(Sun.Y, Sun.X, Sun.Z);
	S.SkyPlace.Ground = S.Show.Ground;
	S.SkyPlace.bFilm = AirParts::FilmClouds();
	// (AIR-SCENE.md item 197: a deck with hills and valleys, lit by the day's sun; "-TheaterAirFlatDeck", the flat lid as before)
	S.SkyPlace.bHills = S.SkyPlace.bFilm && !S.Board.bNight && !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirFlatDeck"));
	// (AIR-SCENE.md item 207: scattered clouds with relief seen from over them; "-TheaterAirWhiteClouds", every top one white
	// as before)
	S.SkyPlace.bRelief = S.SkyPlace.bFilm && !S.Board.bNight && !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirWhiteClouds"));
	// ("-TheaterWeather=0.2" lays the day's cloud over that share of the sky, "-TheaterWeather=deck,0.95" a deck of it:
	// each kind of day for a picture, the battle's own height and seed kept)
	FString Weather;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterWeather="), Weather, false))
	{
		FString Kind, Share = Weather;
		if (Weather.Split(TEXT(","), &Kind, &Share))
		{
			S.Board.Cloud.bDeck = Kind.TrimStartAndEnd() == TEXT("deck");
		}
		S.Board.Cloud.Cover = FMath::Clamp(FCString::Atod(*Share), 0.0, 1.0);
		S.Board.Cloud.Word = "asked";
	}
	S.Sky = AirSky::Lay(S.Board.Cloud, S.SkyPlace);
	// (the painter's own field and ground, for DrawSky's turns on the pool's threads: nothing they read is the frame's)
	S.SkyAside = S.Sky;
	// (the stage's ground copied for the pool; the board's own land reads nothing it changes, so it is handed on as it is)
	S.SkyAside.Ground = Stage && Stage->HasGround() ? (S.Show.Ground ? Stage->GroundAside() : std::function<double(double, double)>()) : S.Show.Ground;
	const FString Moved = S.Sky.MovedWhy.empty() ? FString() : FString::Printf(TEXT(", moved %.0f m %s"), S.Sky.Moved, *AirParts::Wide(S.Sky.MovedWhy));
	UE_LOG(LogTheater, Display, TEXT("Air battle: the sky, %s%s from %.0f to %.0f m%s, %s (%.2f of it laid); %d clouds of %d puffs, %.0f%% of the sky round the target."),
		S.Board.Cloud.bGiven ? TEXT("") : TEXT("(none given) "), S.Sky.Sky.bDeck ? TEXT("a deck") : TEXT("scattered cumulus"), S.Sky.Base, S.Sky.Top,
		*Moved, S.Board.Cloud.Word.empty() ? TEXT("no word") : *AirParts::Wide(S.Board.Cloud.Word), S.Sky.Sky.CoverLaid(), static_cast<int32>(S.Sky.Clouds.size()),
		static_cast<int32>(S.Sky.Puffs.size()), S.Sky.Cover * 100.0);
	if (S.Sky.bHills)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the deck has hills and valleys, the sun on their near sides; its top %.2f as bright as a flat one's."), static_cast<double>(S.Sky.HillsMean.G));
	}
	if (S.Sky.bRelief)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the clouds have relief seen from over them, their crowns lit and their hollows grey."));
	}
	if (S.Sky.Puffs.empty())
	{
		return;
	}
	UMaterialInterface* Highlight = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Highlight.M_Highlight"));
	if (!Highlight)
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: M_Highlight is missing (run Tools/build_content.sh): no clouds are drawn, and falls go on down."));
		return;
	}
	// The puffs drawn from the sheet of cloud shapes (the art director's brief, item 4: torn fragments of our own in
	// place of soft discs) by M_Cloud, which reads the sheet ("Sheet") by the points' first texture coordinate and the
	// sun's way on them by their second (Tools/build_content.py); without M_Cloud (the content not built again yet), the
	// soft discs on M_Highlight, as before. The shadows on the sea stay soft discs on M_Highlight.
	UMaterialInterface* CloudMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Cloud.M_Cloud"));
	if (CloudMaterial && !CloudSheet)
	{
		const AirParts::FSheetMaking& Made = AirParts::WaitSheet();
		// (the edge held, not repeated)
		// (a name of its own each battle: a second battle in one run would otherwise make its sheet over the first,
		// still uncollected, and the engine destroys that one in place on the game thread; the pre-check, 22:11Z)
		CloudSheet = CampaignTextures::CreateFromLevels(Made.Levels, false, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("AirCloudSheet")));
		UE_LOG(LogTheater, Display, TEXT("Air battle: the clouds are cut from %s, %d dots a side."),
			Made.bFromFile ? TEXT("the sheet of real-looking clouds (air-clouds-4x4.png)") : TEXT("the shapes the game paints itself"), Made.Levels.Width);
	}
	// (the material asked first: with no M_Cloud no sheet is made, and its missing must still be said; the pre-check, 22:11Z)
	if (!CloudMaterial)
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: M_Cloud is missing (run Tools/build_content.sh): the clouds are soft discs, not the sheet's shapes."));
	}
	else if (!CloudSheet)
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: the sheet of cloud shapes was not made: the clouds are soft discs."));
		CloudMaterial = nullptr;
	}
	bCloudShapes = CloudMaterial != nullptr;
	S.SkyRooms.SetSprites(bCloudShapes);
	Clouds = NewObject<UProceduralMeshComponent>(this, TEXT("AirClouds"));
	Clouds->bUseAsyncCooking = false;
	Clouds->SetupAttachment(Root);
	Clouds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Clouds->SetCastShadow(false);
	Clouds->RegisterComponent();
	CloudInk = UMaterialInstanceDynamic::Create(bCloudShapes ? CloudMaterial : Highlight, this);
	if (bCloudShapes)
	{
		CloudInk->SetTextureParameterValue(TEXT("Sheet"), CloudSheet);
	}
	CloudShadowInk = UMaterialInstanceDynamic::Create(Highlight, this);
	// (the clouds' sunlit tops a third brighter than their paint: on build 1732, through the battle grade, they read 226
	// to 231 at the 99.5th percentile of the picture, the art director's mark 238 to 245 with no more than about one
	// per cent of it at 250 or over (16:21Z). The paint's top, AirSky.cpp's SunSide, is already 252, so the lift is the
	// ink's; the painter paints the shaded sides, the bases and the shadows that much darker, so that they stand where
	// they were (her 16:31Z). "-TheaterCloudBright=1.2" tries another)
	float CloudBright = 1.3f;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterCloudBright="), CloudBright);
	CloudBright = FMath::Clamp(CloudBright, 0.5f, 3.0f);
	CloudInk->SetScalarParameterValue(TEXT("Brightness"), CloudBright);
	CloudShadowInk->SetScalarParameterValue(TEXT("Brightness"), CloudBright);
	S.SkyRooms.SetInk(CloudBright);
	CloudShadows = NewObject<UProceduralMeshComponent>(this, TEXT("AirCloudShadows"));
	CloudShadows->bUseAsyncCooking = false;
	CloudShadows->SetupAttachment(Root);
	CloudShadows->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CloudShadows->SetCastShadow(false);
	// (under everything see-through, whichever way DrawSky turns the rest: the air kit is at 0 or -30, the clouds at -10
	// or -20, the ground's kit at -20 or -10)
	CloudShadows->SetTranslucentSortPriority(-40);
	CloudShadows->RegisterComponent();
	// (the near clouds' own mesh, drawn after the far ones: DrawSky sets its order with theirs)
	NearClouds = NewObject<UProceduralMeshComponent>(this, TEXT("AirNearClouds"));
	NearClouds->bUseAsyncCooking = false;
	NearClouds->SetupAttachment(Root);
	NearClouds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NearClouds->SetCastShadow(false);
	NearClouds->RegisterComponent();
	SkyOrder = 0;
	SkyNearTurns = 0;
	SkyBothTurns = 0;
	SkyAtOnce = 0;
	SkyLate = 0;
	SkyPaintSeconds = 0.0;
	SkySendSeconds = 0.0;
	SkySlowest = 0.0;
	SkyClockAt = -1.0;
	SkyEyeWas = FVector(0.0, 0.0, -1e9);
	SkyStepWas = 0.0;
	bSkyAtOnce = FParse::Param(FCommandLine::Get(), TEXT("TheaterSkyAtOnce"));
	SkyLays = 0;
	SkyShadePaints = 0;
	SkyLayBytes = 0.0;
	// The first turn of the puffs, to an eye behind the raid; after that DrawSky turns them as the eye moves.
	const AirSky::Vec Drift = S.Sky.DriftAt(S.Show.AirNow());
	const FLinearColor Hour = CloudLight(); // (white by day, dim by night, dimmer yet under the night's own lens)
	const AirSky::Rgb Light(Hour.R, Hour.G, Hour.B);
	const AirSky::Vec FirstEye(S.Board.TargetX, S.Board.TargetY - 6000.0, 5000.0);

	// GS6 (the speed gate's clouds on the graphics chip): the same puffs, turned to the eye where the points are placed,
	// every frame, by M_CloudTurned (Battle/AirSkyChip.inl, the painter's own arithmetic, checked point by point against
	// it by Tools/air_show/air_sky_chip_test). This thread lays a table of the puffs, far to near, in a float picture,
	// and lays it again only when that order has gone stale (a fraction of a millisecond, a few times a second in a
	// fast chase); one mesh, Clouds, made once, reads it. No points are turned, filled or sent as the eye moves, on any
	// thread, and no turn shows late. The shadows on the sea are painted here, alone, as loosely as the far room painted
	// them (a quarter of a millisecond). "-TheaterSkyChip=0" turns them in the two rooms, as before; so does a missing
	// M_CloudTurned (Tools/build_content.sh) or soft discs. "-TheaterSkyChipSort=" the order's staleness, a share of the
	// nearest drawn puff's distance (0.025).
	bSkyChip = false;
	S.SkyChip.reset();
	CloudTable = nullptr;
	int32 ChipAsked = 1;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterSkyChip="), ChipAsked);
	UMaterialInterface* TurnedMaterial = bCloudShapes && ChipAsked != 0
		? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_CloudTurned.M_CloudTurned")) : nullptr;
	if (bCloudShapes && ChipAsked != 0 && !TurnedMaterial)
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: M_CloudTurned is missing (run Tools/build_content.sh): the clouds are turned in the two rooms, as before."));
	}
	UMaterialInstanceDynamic* TurnedInk = nullptr;
	if (TurnedMaterial)
	{
		std::shared_ptr<AirSky::Chip> Laid = std::make_shared<AirSky::Chip>();
		double Sort = AirSky::Chip::DefaultOrderTurn;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterSkyChipSort="), Sort);
		Laid->SetOrderTurn(Sort);
		Laid->SetInk(CloudBright);
		const int32 Wide = AirSky::Chip::Wide, High = Laid->Rows();
		UTexture2D* Picture = UTexture2D::CreateTransient(Wide, High, PF_A32B32G32R32F, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("AirCloudTable")));
		if (Picture && Picture->GetPlatformData() && Picture->GetPlatformData()->Mips.Num() > 0)
		{
			Picture->SRGB = false;
			Picture->Filter = TF_Nearest;
			Picture->AddressX = TA_Clamp;
			Picture->AddressY = TA_Clamp;
			Picture->NeverStream = true;
			Laid->Lay(S.SkyAside, FirstEye, Drift, S.SkyPlace.Sun, Light);
			{
				FTexture2DMipMap& Mip = Picture->GetPlatformData()->Mips[0];
				const int64 Bytes = static_cast<int64>(Wide) * High * 4 * static_cast<int64>(sizeof(float));
				Mip.BulkData.Lock(LOCK_READ_WRITE);
				void* Into = Mip.BulkData.Realloc(Bytes);
				FMemory::Memzero(Into, Bytes);
				FMemory::Memcpy(Into, Laid->Table().data(), FMath::Min<int64>(Bytes, static_cast<int64>(Laid->Table().size() * sizeof(float))));
				Mip.BulkData.Unlock();
			}
			Picture->UpdateResource();
			TurnedInk = UMaterialInstanceDynamic::Create(TurnedMaterial, this);
			TurnedInk->SetTextureParameterValue(TEXT("Sheet"), CloudSheet);
			TurnedInk->SetTextureParameterValue(TEXT("Table"), Picture);
			TurnedInk->SetScalarParameterValue(TEXT("Brightness"), CloudBright);
			TurnedInk->SetScalarParameterValue(TEXT("UnitsPerMetre"), static_cast<float>(UnitsPerMetre));
			CloudTable = Picture;
			S.SkyChip = Laid;
			bSkyChip = true;
			SkyLays = 1;
			SkyLayBytes = static_cast<double>(Laid->RowsUsed()) * Wide * 16.0;
		}
		else
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: the clouds' table could not be made: the clouds are turned in the two rooms, as before."));
		}
	}
	if (bSkyChip)
	{
		// (the shadows alone, into the rooms' own store for them, which the shadows' mesh is made from and filled from)
		AirParts::ShadowsAlone(S.SkyShade, CloudBright);
		std::vector<AirSky::Vec> NoPoints;
		std::vector<uint8_t> NoRgba;
		S.SkyShade.Paint(S.SkyAside, FirstEye, Drift, S.SkyPlace.Sun, Light, NoPoints, NoRgba, &S.SkyRooms.Shadows, &S.SkyRooms.ShadowRgba, nullptr);
		SkyLine = 0.0;
	}
	else
	{
		S.SkyRooms.SetSweep(AirSky::Vec(0.0, 0.0, 0.0)); // (a sky laid again keeps no sweep from the last one's turns)
		S.SkyRooms.PaintBoth(S.SkyAside, FirstEye, Drift, S.SkyPlace.Sun, Light);
		SkyLine = S.SkyRooms.Line();
	}
	// Each room's mesh, its slots fixed (each keeps its triangles, only its points move as the eye does).
	auto Make = [this, &Drift](UProceduralMeshComponent* Mesh, const AirSky::Painter& Brush, int32 Room, const std::vector<AirSky::Vec>& From, const std::vector<uint8_t>& FromRgba,
		TArray<FVector>& Points, TArray<FColor>& Colours, const std::vector<float>* FromUvs, TArray<FVector2D>* Places, TArray<FVector2D>* Ways, UMaterialInterface* Ink)
	{
		const std::vector<int> Made = Brush.Triangles(Room);
		TArray<int32> Triangles;
		Triangles.Reserve(static_cast<int32>(Made.size()));
		for (const int Index : Made)
		{
			Triangles.Add(Index);
		}
		Points.SetNum(static_cast<int32>(From.size()));
		Colours.SetNum(static_cast<int32>(From.size()));
		for (int32 Index = 0; Index < Points.Num(); ++Index)
		{
			const AirSky::Vec& P = From[static_cast<size_t>(Index)];
			Points[Index] = World(P.X, P.Y, P.Z);
			const size_t C = static_cast<size_t>(Index) * 4;
			Colours[Index] = FColor(FromRgba[C], FromRgba[C + 1], FromRgba[C + 2], FromRgba[C + 3]); // (linear already, as the kit's)
		}
		TArray<FVector> Normals;
		Normals.Init(FVector::UpVector, Points.Num());
		Mesh->SetRelativeLocation(WorldVector(Drift.X, Drift.Y, 0.0));
		if (Places && Ways && FromUvs)
		{
			// (the shapes: each point's place on the sheet, and the sun's way on it, behind the eye and ahead)
			AirParts::SheetPlaces(*FromUvs, *Places, *Ways, Points.Num());
			Mesh->CreateMeshSection(0, Points, Triangles, Normals, *Places, *Ways, TArray<FVector2D>(), TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>(), false);
		}
		else
		{
			Mesh->CreateMeshSection(0, Points, Triangles, Normals, TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>(), false);
		}
		Mesh->SetMaterial(0, Ink);
	};
	AirSky::Rooms& SkyRooms = S.SkyRooms;
	const bool bShapes = bCloudShapes;
	if (bSkyChip && TurnedInk)
	{
		// GS6: the chip's one mesh: every slot's points with the painter's triangles, each point's place round its puff
		// and its slot's texel in the table. The chip places every point, so they are made at the mesh's own middle (two
		// a centimetre off, to give it a size), and its bounds are stretched over every cloud it can draw (200 km round:
		// the reach is 20 km, and the eye and the wind's carry stay well inside): it is never left out of the picture,
		// and if the material ever fails the points stay where they are made, where nothing is seen.
		const AirSky::Chip& Laid = *S.SkyChip;
		std::vector<float> RingPlaces, SlotPlaces;
		Laid.PointPlaces(RingPlaces, SlotPlaces);
		const int32 Count = static_cast<int32>(RingPlaces.size() / 2);
		TArray<FVector> Points;
		Points.Init(FVector::ZeroVector, Count);
		TArray<FVector2D> Rings, Slots;
		Rings.SetNum(Count);
		Slots.SetNum(Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const size_t P = static_cast<size_t>(Index) * 2;
			Rings[Index] = FVector2D(RingPlaces[P], RingPlaces[P + 1]);
			Slots[Index] = FVector2D(SlotPlaces[P], SlotPlaces[P + 1]);
		}
		if (Count > 1)
		{
			Points[0] = FVector(-1.0, -1.0, -1.0);
			Points[Count - 1] = FVector(1.0, 1.0, 1.0);
		}
		const std::vector<int> Made = Laid.Triangles();
		TArray<int32> Triangles;
		Triangles.Reserve(static_cast<int32>(Made.size()));
		for (const int Index : Made)
		{
			Triangles.Add(Index);
		}
		TArray<FVector> Normals;
		Normals.Init(FVector::UpVector, Count);
		Clouds->SetBoundsScale(2.0e7f);
		Clouds->SetRelativeLocation(WorldVector(Drift.X, Drift.Y, 0.0));
		// (tc.Speed.AirSkyOnce, tc.Speed.AirSkyTrim, Battle/AirBattleSkyLean.cpp: with either on as the battle opens the
		// mesh is laid there, one face or in pieces; with both 0, as they come, here, as before)
		if (!SkyLeanOpen(TurnedInk))
		{
			Clouds->CreateMeshSection(0, Points, Triangles, Normals, Rings, Slots, TArray<FVector2D>(), TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), false);
			Clouds->SetMaterial(0, TurnedInk);
		}
		CloudInk = TurnedInk;
		CloudPoints.Reset();
		CloudColours.Reset();
		NearCloudPoints.Reset();
		NearCloudColours.Reset();
		UE_LOG(LogTheater, Display, TEXT("Air battle: the clouds turned to the eye on the graphics chip (M_CloudTurned: %d puffs' room in one mesh made once, %d laid, %d left out; -TheaterSkyChip=0 turns them in the two rooms)."),
			Laid.Room(), Laid.Laid(), Laid.Dropped());
	}
	else
	{
		Make(Clouds, SkyRooms.Far, SkyRooms.Far.RoomFor(S.SkyAside), SkyRooms.FarPoints, SkyRooms.FarRgba, CloudPoints, CloudColours, bShapes ? &SkyRooms.FarUvs : nullptr,
			bShapes ? &CloudPlaces : nullptr, bShapes ? &CloudWays : nullptr, CloudInk);
		Make(NearClouds, SkyRooms.Near, SkyRooms.NearRoom(), SkyRooms.NearPoints, SkyRooms.NearRgba, NearCloudPoints, NearCloudColours, bShapes ? &SkyRooms.NearUvs : nullptr,
			bShapes ? &NearCloudPlaces : nullptr, bShapes ? &NearCloudWays : nullptr, CloudInk);
	}
	Make(CloudShadows, SkyRooms.Far, AirSky::Painter::MostShadows, SkyRooms.Shadows, SkyRooms.ShadowRgba, ShadowPoints, ShadowColours, nullptr, nullptr, nullptr, CloudShadowInk);
	// (drawn: now the deck is where falls pass out of sight; the field outlives the flight core's hold on it, both
	// being the battle state's)
	if (S.Sky.DeckTop > 0.0)
	{
		const AirSky::Field* Laid = &S.Sky;
		S.Show.CloudTop = S.Sky.DeckTop;
		S.Show.DeckAt = [Laid](double X, double Y)
		{
			AirShow::DeckSpan Here;
			Here.Hide = Laid->DeckAt(X, Y, &Here.Foot);
			return Here;
		};
		// (drawn, more than half, within five sixths of the clouds' reach from the eye: past it, falls go on down)
		S.Show.DeckReach = AirSky::Reach * 5.0 / 6.0;
		// (no tile's foot under the laid base: under it, under the deck for good)
		S.Show.DeckBase = S.Sky.Base;
	}
}

void AAirBattle::LayZenith()
{
	FAirBattleState& S = *State;
	FString Asked;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterZenith="), Asked, false))
	{
		TArray<FString> Parts;
		Asked.ParseIntoArray(Parts, TEXT(","), false);
		double* const Into[] = { &ZenithStrength, &ZenithFrom };
		for (int32 K = 0; K < Parts.Num() && K < 2; ++K)
		{
			if (!Parts[K].TrimStartAndEnd().IsEmpty())
			{
				*Into[K] = FCString::Atod(*Parts[K]);
			}
		}
	}
	ZenithStrength = FMath::Clamp(ZenithStrength, 0.0, 12.0);
	ZenithFrom = FMath::Clamp(ZenithFrom, 0.0, 80.0);
	// (by night the sky is the night's; with the battle's own sky left out, the engine's is not lifted)
	if (S.Board.bNight || ZenithStrength <= 0.0 || FParse::Param(FCommandLine::Get(), TEXT("TheaterNoAirSky")))
	{
		return;
	}
	UMaterialInterface* GlowMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Glow.M_Glow"));
	if (!GlowMaterial)
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: M_Glow is missing (run Tools/build_content.sh): the sky looking up is the engine's alone."));
		return;
	}
	// A bowl 9 km round the eye, inside the haze's start (15 km), so no haze lies on it, and past every cloud and
	// aircraft near enough to matter: rings from ZenithFrom up, 48 a ring. Its colour is the lift's tint, its alpha
	// how much of it: none at ZenithFrom, all of it at the zenith, rising as the sky's own blue thins (the eye's path
	// through the air up there is shortest). The tint from the battle's grade worked back (contrast 1.42 about 0.18,
	// red 1.08 and blue 0.87, colour kept 0.55 to 0.72): to bring the zenith from (22, 27, 37) to about (55, 105, 185)
	// it wants about 0.01, 0.09 and 0.35 more light in red, green and blue, before the grade.
	// (The art director on build 1780, 20 November 2026: at 0.3 from 25 degrees the overhead read 43 to 50 at 7,500 m,
	// still a dusk; her mark stands at 90 to 110. Worked back through the grade from those two readings, 29 with none
	// and about 46 at 0.3, the mark wants some four times the light: 1.3, from 12 degrees so the blue begins lower.
	// The Mac's picture run tries 0.9, 1.3 and 1.8 for her to pick from.)
	// (Build 1786's sweep, 20 November 23:00Z: over Bremen at 7,500 m the sky 40 to 50 degrees up read (40, 41, 62) at
	// 0.9 and (42, 47, 78) at 1.8, the lift moving it some six levels of green and sixteen of blue for each 0.9, about a
	// sixth of what the working back promised; and the mark is a sky blue with near twice as much green as the tint
	// had. So the tint greener, (12, 110, 255), and 6 at 7,500 m: by those steps about (50, 100, 150) there, some 90 to
	// 95 graded; the Mac's picture run tries 4, 6 and 9.)
	const double Radius = 9000.0 * UnitsPerMetre;
	const int32 Around = 48;
	const double Rings[] = { 0.0, 0.08, 0.18, 0.3, 0.45, 0.6, 0.75, 0.88, 1.0 };
	const int32 RingCount = UE_ARRAY_COUNT(Rings);
	const double Low = FMath::DegreesToRadians(ZenithFrom);
	// (the art director, 23:06Z: strongest straight up, fading to nothing at the foot so the horizon keeps its pale
	// band, as the rings already lay it; and a little weaker on the sun's side, the sky paler toward the sun as a real
	// one is: up to a third less looking straight at it, nothing off across the sun's way or away from it)
	const FVector SunWay = TowardSun().GetSafeNormal();
	TArray<FVector> Points;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FColor> Colours;
	for (int32 R = 0; R < RingCount; ++R)
	{
		const double Up = Low + (UE_DOUBLE_HALF_PI - Low) * Rings[R];
		const double Rise = (FMath::Sin(Up) - FMath::Sin(Low)) / FMath::Max(1e-6, 1.0 - FMath::Sin(Low));
		const uint8 Share = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(255.0 * FMath::Pow(FMath::Clamp(Rise, 0.0, 1.0), 1.5)), 0, 255));
		const int32 Count = R == RingCount - 1 ? 1 : Around;
		for (int32 K = 0; K < Count; ++K)
		{
			const double Round = 2.0 * UE_DOUBLE_PI * K / Around;
			const FVector Way(FMath::Cos(Up) * FMath::Cos(Round), FMath::Cos(Up) * FMath::Sin(Round), FMath::Sin(Up));
			const double Toward = FMath::Max(0.0, FVector::DotProduct(Way, SunWay));
			const uint8 Here = static_cast<uint8>(FMath::RoundToInt32(Share * (1.0 - 0.33 * Toward * Toward)));
			Points.Add(Way * Radius);
			Normals.Add(-Way);
			Colours.Add(FColor(12, 110, 255, Here));
		}
	}
	for (int32 R = 0; R + 1 < RingCount; ++R)
	{
		const int32 Here = R * Around;
		const int32 Next = (R + 1) * Around;
		for (int32 K = 0; K < Around; ++K)
		{
			const int32 K2 = (K + 1) % Around;
			if (R + 1 == RingCount - 1)
			{
				Triangles.Append({ Here + K, Here + K2, Next });
			}
			else
			{
				Triangles.Append({ Here + K, Here + K2, Next + K2, Here + K, Next + K2, Next + K });
			}
		}
	}
	Zenith = NewObject<UProceduralMeshComponent>(this, TEXT("AirZenith"));
	Zenith->bUseAsyncCooking = false;
	Zenith->SetupAttachment(Root);
	Zenith->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Zenith->SetCastShadow(false);
	// (behind every other see-through thing: the cloud shadows are at -40, the clouds and kits from -30 up)
	Zenith->SetTranslucentSortPriority(-50);
	Zenith->RegisterComponent();
	Zenith->CreateMeshSection(0, Points, Triangles, Normals, TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>(), false);
	ZenithInk = UMaterialInstanceDynamic::Create(GlowMaterial, this);
	ZenithInk->SetScalarParameterValue(TEXT("Strength"), 0.0f);
	Zenith->SetMaterial(0, ZenithInk);
	ZenithShown = -1.0;
	UE_LOG(LogTheater, Display, TEXT("Air battle: the sky looking up lifted toward a deep blue, %.2f at 7,500 m, from %.0f degrees up."), ZenithStrength, ZenithFrom);
}

void AAirBattle::ZenithAt(const FVector& EyeWorld)
{
	if (!Zenith || !ZenithInk)
	{
		return;
	}
	Zenith->SetWorldLocation(EyeWorld);
	// (the air over the eye thins as it climbs, the engine's sky looking up darkening with it: the low haze keeps the
	// sky light below about 1,000 m (it thins by half every 1,200 m or so), so the lift is none there, rising evenly to
	// all of ZenithStrength at a B-17's 7,500 m, a little more higher still)
	const double High = FMath::Max(0.0, EyeWorld.Z / UnitsPerMetre);
	const double Want = ZenithStrength * FMath::Clamp((High - 1000.0) / 6500.0, 0.0, 1.2);
	if (FMath::Abs(Want - ZenithShown) > 0.002)
	{
		ZenithShown = Want;
		ZenithInk->SetScalarParameterValue(TEXT("Strength"), static_cast<float>(Want));
	}
}

void AAirBattle::LayHazeBand()
{
	FAirBattleState& S = *State;
	FString Asked;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterHazeBand="), Asked, false))
	{
		TArray<FString> Parts;
		Asked.ParseIntoArray(Parts, TEXT(","), false);
		double* const Into[] = { &HazeBandStrength, &HazeBandFrom, &HazeBandFull };
		for (int32 K = 0; K < Parts.Num() && K < 3; ++K)
		{
			if (!Parts[K].TrimStartAndEnd().IsEmpty())
			{
				*Into[K] = FCString::Atod(*Parts[K]);
			}
		}
	}
	HazeBandStrength = FMath::Clamp(HazeBandStrength, 0.0, 3.0);
	HazeBandFrom = FMath::Max(0.0, HazeBandFrom);
	HazeBandFull = FMath::Max(HazeBandFrom + 1.0, HazeBandFull);
	// (the sea's square: the stage's, 200 km each way from the board's target (AirStage::BuildSea), or with no stage
	// the scene's own, 300 km (LayGround); both centred on the target)
	SeaMiddle = World(S.Board.TargetX, S.Board.TargetY, 0.0);
	SeaHalf = (Stage && Stage->IsRaised() ? 200000.0 : 300000.0) * UnitsPerMetre;
	if (S.Board.bNight || HazeBandStrength <= 0.0)
	{
		return;
	}
	UMaterialInterface* Ink = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Highlight.M_Highlight"));
	if (!Ink)
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: M_Highlight is missing (run Tools/build_content.sh): no haze band over the horizon."));
		return;
	}
	HazeBand = NewObject<UProceduralMeshComponent>(this, TEXT("AirHazeBand"));
	HazeBand->bUseAsyncCooking = false;
	HazeBand->SetupAttachment(Root);
	HazeBand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HazeBand->SetCastShadow(false);
	// (behind every other see-through thing but the zenith's bowl, -50: the cloud shadows are at -40, the clouds and
	// kits from -30 up, so a cloud far out still draws over it)
	HazeBand->SetTranslucentSortPriority(-48);
	HazeBand->RegisterComponent();
	HazeBandInk = UMaterialInstanceDynamic::Create(Ink, this);
	HazeBandInk->SetScalarParameterValue(TEXT("Brightness"), 1.0f);
	// (over the sea the band is the sea's haze, bluer: the art director on 2b177386's frames, 22 November 04:16Z, "haze is
	// still milky", the band in the land's colour over Midway and Pearl)
	const bool bBandOverLand = S.Board.Painted();
	HazeBandInk->SetVectorParameterValue(TEXT("Tint"), (bBandOverLand ? AirParts::AirHazeInk : AirParts::SeaHazeInk()) * static_cast<float>(HazeBandStrength));
	HazeBandInk->SetScalarParameterValue(TEXT("Opacity"), 0.0f);
	HazeBandLaidAt = FVector(1e30, 1e30, 1e30);
	HazeBandShown = -1.0;
	UE_LOG(LogTheater, Display, TEXT("Air battle: a haze band over the sea's far edge (the sea %.0f km each way), %.2f of the haze's brightness, from an eye %.0f m up, all of it from %.0f m."),
		SeaHalf / UnitsPerMetre / 1000.0, HazeBandStrength, HazeBandFrom, HazeBandFull);
}

void AAirBattle::LayDeckShade()
{
	bDeckShade = false;
	UDirectionalLightComponent* Key = BattleKey.Get();
	if (!State.IsValid() || !Key || !State->Sky.Sky.bDeck || State->Board.bNight || FParse::Param(FCommandLine::Get(), TEXT("TheaterNoDeckShade")))
	{
		return;
	}
	UMaterialInterface* ShadeMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_DeckShade.M_DeckShade"));
	if (!ShadeMaterial)
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: M_DeckShade is missing (run Tools/build_content.sh): under the deck the sun is dimmed by the eye's height alone."));
		return;
	}
	AirSky::DeckShade Shade = AirSky::ShadeOf(State->Sky);
	if (Shade.Side <= 0)
	{
		return;
	}
	// (the target under its break in the sun: the light through the break itself falls kilometres down-sun of it)
	const AirSky::Vec Aim(State->Sky.TargetX, State->Sky.TargetY, AirGround::BoardLand::LandHigh), Toward = State->SkyPlace.Sun.Unit(AirSky::Vec(0.0, 0.0, 1.0));
	const double Shaded = Shade.At(Aim, Toward);
	const bool bOpened = AirSky::OpenTarget(Shade, State->Sky, Toward);
	DeckShadeSheet = DeckShadePicture(Shade);
	if (!DeckShadeSheet)
	{
		return;
	}
	const double U = UnitsPerMetre;
	const FTransform& Here = GetActorTransform();
	const FVector Corner = Here.TransformPosition(World(Shade.Origin.X, Shade.Origin.Y, 0.0));
	const FVector Middle = Here.TransformPosition(World(0.0, 0.0, Shade.Z));
	const FVector Tops = Here.TransformPosition(World(0.0, 0.0, Shade.Top));
	FVector SunWay = TowardSun().GetSafeNormal();
	SunWay.Z = FMath::Max(0.05, SunWay.Z);
	DeckShadeInk = UMaterialInstanceDynamic::Create(ShadeMaterial, this);
	DeckShadeInk->SetTextureParameterValue(TEXT("Shade"), DeckShadeSheet);
	DeckShadeInk->SetVectorParameterValue(TEXT("SunWay"), FLinearColor(static_cast<float>(SunWay.X), static_cast<float>(SunWay.Y), static_cast<float>(SunWay.Z), 0.0f));
	DeckShadeInk->SetVectorParameterValue(TEXT("Origin"), FLinearColor(static_cast<float>(Corner.X), static_cast<float>(Corner.Y), 0.0f, 0.0f));
	DeckShadeInk->SetScalarParameterValue(TEXT("Period"), static_cast<float>(Shade.Period * U));
	DeckShadeInk->SetScalarParameterValue(TEXT("DeckZ"), static_cast<float>(Middle.Z));
	DeckShadeInk->SetScalarParameterValue(TEXT("DeckTop"), static_cast<float>(Tops.Z));
	DeckShadeInk->SetScalarParameterValue(TEXT("Fade"), static_cast<float>(100.0 * U));
	Key->SetLightFunctionMaterial(DeckShadeInk);
	// (drawn to the haze's far end and past it; where it is not drawn, the deck's mean)
	Key->SetLightFunctionFadeDistance(static_cast<float>(400000.0 * U));
	Key->SetLightFunctionDisabledBrightness(static_cast<float>(Shade.Mean()));
	bDeckShade = true;
	UE_LOG(LogTheater, Display, TEXT("Air battle: the deck's shade on the sun, %d squares a side over %.0f km, %.2f of the sun through a tile, %.2f on the whole; read at %.0f m, none over %.0f m."),
		Shade.Side, Shade.Period / 1000.0, Shade.Through, Shade.Mean(), Shade.Z, Shade.Top);
	if (bOpened)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the target under its break in the clouds gets %.2f of the sun (%.2f through the deck alone), all of it out to %.1f km."),
			Shade.At(Aim, Toward), Shaded, AirSky::TargetSunWhole / 1000.0);
	}
}

UTexture2D* AAirBattle::DeckShadePicture(const AirSky::DeckShade& Shade)
{
	// (the picture laid on the world's own axes: the scene's x is the board's y (World), so each row of the picture
	// is a column of the shade's)
	const int32 Side = Shade.Side;
	if (Side <= 0)
	{
		return nullptr;
	}
	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(Side * Side);
	for (int32 Row = 0; Row < Side; ++Row)
	{
		for (int32 Col = 0; Col < Side; ++Col)
		{
			const uint8 Light = Shade.Light[static_cast<size_t>(Col) * static_cast<size_t>(Side) + static_cast<size_t>(Row)];
			Pixels[Row * Side + Col] = FColor(Light, Light, Light, 255);
		}
	}
	return CampaignTextures::Create(Side, Side, Pixels, false, true, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("AirDeckShade")));
}

void AAirBattle::LayDeckSheet()
{
	if (!State.IsValid() || !State->Sky.Sky.bDeck || State->Board.bNight || State->Sky.Clouds.empty() || FParse::Param(FCommandLine::Get(), TEXT("TheaterNoDeckSheet")))
	{
		return;
	}
	UMaterialInterface* Ink = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Highlight.M_Highlight"));
	if (!Ink)
	{
		return;
	}
	const AirSky::Field& Sky = State->Sky;
	// (how solid the far sheet is: an overcast's whole, a broken deck's two thirds or so, so a pale strip can stay at
	// the horizon under it; "-TheaterDeckSheet=0.65" sets it for the day's cover of 0.77)
	const double Cover = Sky.Sky.CoverLaid();
	double Solid = 0.4 + 0.6 * FMath::SmoothStep(0.6, 1.0, Cover);
	double Asked = -1.0;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterDeckSheet="), Asked) && Asked >= 0.0)
	{
		Solid = FMath::Clamp(Asked, 0.0, 1.0);
	}
	DeckSheetZ = 0.5 * (Sky.Base + Sky.Top);
	// (an annulus round the eye at the deck's middle: none within 14 km, where the drawn tiles still stand, all of it
	// from 20 km, where they have thinned into the haze (AirSky::Reach), out past the sea's far edge; rings close
	// enough near in for the haze to lie on it smoothly)
	const double U = UnitsPerMetre;
	const double Rings[] = { 14000.0, 17000.0, 20000.0, 26000.0, 35000.0, 50000.0, 75000.0, 115000.0, 180000.0, 300000.0, 600000.0 };
	const int32 RingCount = UE_ARRAY_COUNT(Rings);
	const int32 Around = 72;
	TArray<FVector> Points;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FColor> Colours;
	// (as bright as the drawn tiles are taken together: white under a flat lid, less where they have hills with a shaded side.
	// The ink takes a point's bytes as light)
	const auto Byte = [](float Share) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(255.0f * Share), 0, 255)); };
	const uint8 Red = Byte(Sky.HillsMean.R), Green = Byte(Sky.HillsMean.G), Blue = Byte(Sky.HillsMean.B);
	for (int32 R = 0; R < RingCount; ++R)
	{
		const double In = FMath::SmoothStep(14000.0, 20000.0, Rings[R]);
		const uint8 Share = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(255.0 * Solid * In), 0, 255));
		for (int32 K = 0; K < Around; ++K)
		{
			const double Round = 2.0 * UE_DOUBLE_PI * K / Around;
			Points.Add(FVector(FMath::Cos(Round), FMath::Sin(Round), 0.0) * (Rings[R] * U));
			Normals.Add(FVector::UpVector);
			Colours.Add(FColor(Red, Green, Blue, Share));
		}
	}
	for (int32 R = 0; R + 1 < RingCount; ++R)
	{
		for (int32 K = 0; K < Around; ++K)
		{
			const int32 A = R * Around + K, B = R * Around + (K + 1) % Around, C = (R + 1) * Around + (K + 1) % Around, D = (R + 1) * Around + K;
			// (both ways round: seen from under the deck as well as from over it)
			Triangles.Append({ A, B, C, A, C, D, A, C, B, A, D, C });
		}
	}
	DeckSheet = NewObject<UProceduralMeshComponent>(this, TEXT("AirDeckSheet"));
	DeckSheet->bUseAsyncCooking = false;
	DeckSheet->SetupAttachment(Root);
	DeckSheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DeckSheet->SetCastShadow(false);
	// (over the haze band, -48, under every cloud, -30 up: the drawn tiles stand over it where they reach)
	DeckSheet->SetTranslucentSortPriority(-45);
	DeckSheet->RegisterComponent();
	DeckSheet->CreateMeshSection(0, Points, Triangles, Normals, TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>(), false);
	DeckSheetInk = UMaterialInstanceDynamic::Create(Ink, this);
	// (as bright as the clouds' own ink, LaySky's "-TheaterCloudBright")
	float CloudBright = 1.3f;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterCloudBright="), CloudBright);
	DeckSheetInk->SetScalarParameterValue(TEXT("Brightness"), CloudBright);
	DeckSheetInk->SetScalarParameterValue(TEXT("Opacity"), 1.0f);
	DeckSheet->SetMaterial(0, DeckSheetInk);
	DeckSheetShown = -2.0;
	UE_LOG(LogTheater, Display, TEXT("Air battle: the deck carried on to the horizon as one sheet at %.0f m, %.2f solid (cover %.2f)."), DeckSheetZ, Solid, Cover);
	AskDeckTops();
}

/** The far deck's two pictures (AirSky::FarTopsOf) with their smaller copies, as they are painted aside: what the job on the
 * painters' threads holds, and the battle too. */
struct FAirDeckTops
{
	AirSky::Field Sky; // (the battle's own as laid, without its ground, which the job must not ask)
	AirSky::Vec Sun;
	AirSky::Vec Corner;
	double Period = 0.0, Sunny = 0.0, Covered = 0.0, Asked = 0.0;
	CampaignTextures::FLevels Levels[2]; // (the cloud, the sun on it)
};

namespace
{
	/** The rings the far deck's pictures lie on: from the eye, metres, and how much of them is shown there (none within
	 * 14 km, all from 20 to 30 km, none from 80 km, where the plain sheet goes on alone into the haze). */
	constexpr double DeckTopsRings[] = { 14000.0, 15500.0, 17000.0, 18500.0, 20000.0, 30000.0, 38000.0, 46000.0, 55000.0, 64000.0, 72000.0, 80000.0 };
	constexpr int32 DeckTopsAround = 72;

	/** The rings' points round the eye, in Unreal's units, and each point's place on the pictures with the eye over
	 * EyeX, EyeY (board metres). The pictures' numbers are kept small, near the eye's own square: a mesh keeps them as
	 * half floats. The scene's x is the board's y (AAirBattle::World). */
	void DeckTopsPoints(const FAirDeckTops& Made, double EyeX, double EyeY, double Units, TArray<FVector>& Points, TArray<FVector2D>& Places)
	{
		const double AtU = (EyeX - Made.Corner.X) / Made.Period, AtV = (EyeY - Made.Corner.Y) / Made.Period;
		const double HereU = AtU - FMath::FloorToDouble(AtU + 0.5), HereV = AtV - FMath::FloorToDouble(AtV + 0.5);
		Points.Reset();
		Places.Reset();
		for (const double Ring : DeckTopsRings)
		{
			for (int32 K = 0; K < DeckTopsAround; ++K)
			{
				const double Round = 2.0 * UE_DOUBLE_PI * K / DeckTopsAround;
				const double X = Ring * FMath::Cos(Round), Y = Ring * FMath::Sin(Round);
				Points.Add(FVector(X, Y, 0.0) * Units);
				Places.Add(FVector2D(HereU + Y / Made.Period, HereV + X / Made.Period));
			}
		}
	}
}

void AAirBattle::AskDeckTops()
{
	if (!State.IsValid() || !State->Sky.bHills || FParse::Param(FCommandLine::Get(), TEXT("TheaterAirPlainFarDeck")))
	{
		return;
	}
	DeckTopsMade = MakeShared<FAirDeckTops, ESPMode::ThreadSafe>();
	DeckTopsMade->Sky = State->Sky;
	DeckTopsMade->Sky.Ground = nullptr;
	DeckTopsMade->Sun = State->SkyPlace.Sun;
	DeckTopsMade->Asked = FPlatformTime::Seconds();
	DeckTopsPainting = AirBands::Aside([Made = DeckTopsMade]()
	{
		const AirSky::FarTops Tops = AirSky::FarTopsOf(Made->Sky, Made->Sun);
		Made->Sky = AirSky::Field();
		if (Tops.Side <= 0)
		{
			return;
		}
		Made->Corner = Tops.Origin;
		Made->Period = Tops.Period;
		Made->Sunny = Tops.Sunny;
		Made->Covered = Tops.Covered;
		for (int32 Which = 0; Which < 2; ++Which)
		{
			const std::vector<uint8_t>& Rgba = Which == 0 ? Tops.Cloud : Tops.Sun;
			TArray<FColor> Pixels;
			Pixels.SetNumUninitialized(Tops.Side * Tops.Side);
			for (int32 Index = 0; Index < Pixels.Num(); ++Index)
			{
				const size_t C = static_cast<size_t>(Index) * 4;
				Pixels[Index] = FColor(Rgba[C], Rgba[C + 1], Rgba[C + 2], Rgba[C + 3]);
			}
			// (plain numbers, not colours, as the clouds' own sheet)
			CampaignTextures::MakeLevels(Tops.Side, Tops.Side, Pixels, false, Made->Levels[Which], true);
		}
	});
}

void AAirBattle::LayDeckTops()
{
	if (!DeckTopsPainting.IsValid() || !DeckTopsMade.IsValid())
	{
		return;
	}
	// (a picture run waits for it, so that every picture has it)
	if (ShotFolder.IsEmpty() && !DeckTopsPainting.IsReady())
	{
		return;
	}
	DeckTopsPainting.Wait();
	DeckTopsPainting = TFuture<void>();
	UMaterialInterface* Ink = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Cloud.M_Cloud"));
	if (!Ink || !DeckSheet || DeckTopsMade->Period <= 0.0)
	{
		DeckTopsMade.Reset();
		return;
	}
	TArray<FVector> Points, Normals;
	TArray<FVector2D> Places;
	TArray<FColor> Colours;
	TArray<int32> Triangles;
	DeckTopsPoints(*DeckTopsMade, 0.0, 0.0, UnitsPerMetre, Points, Places);
	Normals.Init(FVector::UpVector, Points.Num());
	const int32 RingCount = UE_ARRAY_COUNT(DeckTopsRings);
	for (int32 R = 0; R < RingCount; ++R)
	{
		const double Part = FMath::SmoothStep(14000.0, 20000.0, DeckTopsRings[R]) * (1.0 - FMath::SmoothStep(30000.0, 80000.0, DeckTopsRings[R]));
		const uint8 Share = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(255.0 * Part), 0, 255));
		for (int32 K = 0; K < DeckTopsAround; ++K)
		{
			Colours.Add(FColor(255, 255, 255, Share));
			if (R + 1 < RingCount)
			{
				// (M_Cloud is seen from both sides: one way round is enough)
				const int32 A = R * DeckTopsAround + K, B = R * DeckTopsAround + (K + 1) % DeckTopsAround;
				Triangles.Append({ A, B, B + DeckTopsAround, A, B + DeckTopsAround, A + DeckTopsAround });
			}
		}
	}
	float CloudBright = 1.3f;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterCloudBright="), CloudBright);
	CloudBright = FMath::Clamp(CloudBright, 0.5f, 3.0f);
	for (int32 Which = 0; Which < 2; ++Which)
	{
		// (read through the filter for pictures seen at a slant, for it is never seen any other way)
		DeckTopsSheet[Which] = CampaignTextures::CreateFromLevels(DeckTopsMade->Levels[Which], true,
			MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), Which == 0 ? TEXT("AirDeckTops") : TEXT("AirDeckTopsSun")), false, true);
		DeckTopsMade->Levels[Which] = CampaignTextures::FLevels();
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, Which == 0 ? TEXT("AirDeckTopsMesh") : TEXT("AirDeckTopsSunMesh"));
		Mesh->bUseAsyncCooking = false;
		Mesh->SetupAttachment(Root);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		// (over the plain sheet, -45, the sun over the cloud; the drawn clouds over both)
		Mesh->SetTranslucentSortPriority(Which == 0 ? -44 : -43);
		Mesh->RegisterComponent();
		Mesh->CreateMeshSection(0, Points, Triangles, Normals, Places, Colours, TArray<FProcMeshTangent>(), false);
		DeckTops[Which] = Mesh;
		UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Ink, this);
		Paint->SetTextureParameterValue(TEXT("Sheet"), DeckTopsSheet[Which]);
		Paint->SetScalarParameterValue(TEXT("Brightness"), CloudBright);
		// (the paints the drawn tiles have: the shaded side's as the painter hands it to the ink, the sunlit top's whole)
		const AirSky::Rgb Tint = Which == 0 ? AirSky::FilmShadeSide * (1.0 / CloudBright) : AirSky::SunSide;
		Paint->SetVectorParameterValue(TEXT("Tint"), FLinearColor(Tint.R, Tint.G, Tint.B, 1.0f));
		Mesh->SetMaterial(0, Paint);
		Mesh->SetVisibility(false);
		DeckTopsInk[Which] = Paint;
	}
	DeckTopsAt60 = FVector2D(1.0e12, 1.0e12);
	DeckTopsShown = -1.0;
	UE_LOG(LogTheater, Display, TEXT("Air battle: the deck's hills go on past the drawn tiles, 14 to 80 km from the eye: %.2f of it cloud, %.2f of that in the sun; painted aside, there %.2f s after it was asked for."),
		DeckTopsMade->Covered, DeckTopsMade->Sunny, FPlatformTime::Seconds() - DeckTopsMade->Asked);
}

void AAirBattle::DeckTopsAt(const FVector& EyeWorld, double Over)
{
	LayDeckTops();
	if (!DeckTops[0] || !DeckTops[1] || !DeckTopsInk[0] || !DeckTopsInk[1] || !DeckTopsMade.IsValid())
	{
		return;
	}
	// (tops: seen from over the deck alone, coming as the eye climbs out of its upper half; under it the plain sheet is
	// the base's grey, as before)
	const double Shown = FMath::Clamp(2.0 * Over - 1.0, 0.0, 1.0);
	if (FMath::Abs(Shown - DeckTopsShown) >= 0.01 || (Shown <= 0.0) != (DeckTopsShown <= 0.0))
	{
		DeckTopsShown = Shown;
		for (int32 Which = 0; Which < 2; ++Which)
		{
			DeckTops[Which]->SetVisibility(Shown > 0.0);
			DeckTopsInk[Which]->SetScalarParameterValue(TEXT("Opacity"), static_cast<float>(Shown));
		}
	}
	if (Shown <= 0.0)
	{
		return;
	}
	const FVector Local = GetActorTransform().InverseTransformPosition(EyeWorld);
	const FVector2D Under(Local.Y / UnitsPerMetre, Local.X / UnitsPerMetre); // (board x, y)
	if (FVector2D::DistSquared(Under, DeckTopsAt60) < 60.0 * 60.0)
	{
		return;
	}
	DeckTopsAt60 = Under;
	TArray<FVector> Points;
	TArray<FVector2D> Places;
	DeckTopsPoints(*DeckTopsMade, Under.X, Under.Y, UnitsPerMetre, Points, Places);
	const FVector Middle = GetActorTransform().TransformPosition(World(Under.X, Under.Y, DeckSheetZ));
	for (int32 Which = 0; Which < 2; ++Which)
	{
		DeckTops[Which]->SetWorldLocation(Middle);
		DeckTops[Which]->UpdateMeshSection(0, Points, TArray<FVector>(), Places, TArray<FColor>(), TArray<FProcMeshTangent>());
	}
}

void AAirBattle::LayCirrus()
{
	if (!State.IsValid() || State->Sky.Sky.bDeck || State->Board.bNight || FParse::Param(FCommandLine::Get(), TEXT("TheaterNoCirrus")))
	{
		return;
	}
	const AirSky::Field& Sky = State->Sky;
	// (a clear day's whole, a fair day's a little, none from a scattered day's 0.39 up; "-TheaterCirrus=1" asks for it
	// whatever the day)
	double Strength = 1.0 - FMath::SmoothStep(0.05, 0.32, Sky.Sky.CoverLaid());
	float Asked = -1.0f;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterCirrus="), Asked) && Asked >= 0.0f)
	{
		Strength = FMath::Clamp(static_cast<double>(Asked), 0.0, 2.0);
	}
	if (Strength < 0.02)
	{
		return;
	}
	UMaterialInterface* Ink = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Highlight.M_Highlight"));
	if (!Ink)
	{
		return;
	}
	// Bundles of thin threads 8 to 10 km up, each along the wind aloft (backed a little from the low wind), the threads
	// fanning out and hooking one way at their downwind ends (mares' tails), soft at their sides and ends. Laid round the
	// target out to 45 km, the same every time for the day.
	FRandomStream Roll(1786 + static_cast<int32>(Sky.Base));
	const double Way = Sky.WindWay + 0.35;
	TArray<FVector> Points;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FColor> Colours;
	const int32 Bundles = FMath::RoundToInt32(8.0 + 10.0 * FMath::Min(Strength, 1.0));
	for (int32 Bundle = 0; Bundle < Bundles; ++Bundle)
	{
		const double Turn = Way + Roll.FRandRange(-0.2f, 0.2f);
		const FVector2D Along(FMath::Cos(Turn), FMath::Sin(Turn));
		const FVector2D Across(-Along.Y, Along.X);
		const double Range = Roll.FRandRange(3000.0f, 45000.0f), Bear = Roll.FRandRange(0.0f, 6.2831853f);
		const FVector2D Middle(Sky.TargetX + Range * FMath::Cos(Bear), Sky.TargetY + Range * FMath::Sin(Bear));
		const double Z = Roll.FRandRange(8000.0f, 10000.0f);
		const double Long = Roll.FRandRange(5000.0f, 16000.0f), Wide = Roll.FRandRange(600.0f, 2200.0f);
		const double Hook = Roll.FRandRange(-0.25f, 0.25f) * Wide;
		const int32 Threads = Roll.RandRange(3, 7);
		for (int32 Thread = 0; Thread < Threads; ++Thread)
		{
			const double Off = Roll.FRandRange(-0.5f, 0.5f) * Wide;
			const double Length = Long * Roll.FRandRange(0.45f, 1.0f);
			const double Start = Roll.FRandRange(-0.5f, 0.5f) * (Long - Length);
			const double Thick = Roll.FRandRange(70.0f, 260.0f);
			const double Peak = FMath::Min(1.0, Strength * Roll.FRandRange(0.18f, 0.42f));
			const int32 Steps = 12;
			const int32 First = Points.Num();
			for (int32 K = 0; K <= Steps; ++K)
			{
				const double Share = static_cast<double>(K) / Steps;
				const double Down = Start + (Share - 0.5) * Length;
				const double Bend = Hook * FMath::Square(FMath::Max(0.0, Share - 0.6) / 0.4);
				const double Fade = FMath::Pow(FMath::Sin(UE_DOUBLE_PI * Share), 0.6) * (0.65 + 0.35 * Roll.FRand());
				const uint8 Alpha = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(255.0 * Peak * Fade), 0, 255));
				const double Spread = Thick * (0.6 + 0.6 * Share);
				for (int32 Side = -1; Side <= 1; ++Side)
				{
					const FVector2D P = Middle + Along * Down + Across * (Off + Bend + Side * Spread);
					Points.Add(World(P.X, P.Y, Z));
					Normals.Add(FVector::UpVector);
					Colours.Add(FColor(255, 255, 255, Side == 0 ? Alpha : 0));
				}
			}
			for (int32 K = 0; K < Steps; ++K)
			{
				for (int32 Side = 0; Side < 2; ++Side)
				{
					const int32 A = First + K * 3 + Side, B = A + 1, C = A + 4, D = A + 3;
					// (both ways round: seen from under it, and from over it on the way up)
					Triangles.Append({ A, B, C, A, C, D, A, C, B, A, D, C });
				}
			}
		}
	}
	Cirrus = NewObject<UProceduralMeshComponent>(this, TEXT("AirCirrus"));
	Cirrus->bUseAsyncCooking = false;
	Cirrus->SetupAttachment(Root);
	Cirrus->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cirrus->SetCastShadow(false);
	// (high over everything: drawn after the haze band, -48, before every cloud and the deck's far sheet)
	Cirrus->SetTranslucentSortPriority(-47);
	Cirrus->RegisterComponent();
	Cirrus->CreateMeshSection(0, Points, Triangles, Normals, TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>(), false);
	CirrusInk = UMaterialInstanceDynamic::Create(Ink, this);
	CirrusInk->SetScalarParameterValue(TEXT("Brightness"), 1.0f);
	CirrusInk->SetScalarParameterValue(TEXT("Opacity"), 1.0f);
	CirrusInk->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.93f, 0.95f, 1.0f, 1.0f));
	Cirrus->SetMaterial(0, CirrusInk);
	UE_LOG(LogTheater, Display, TEXT("Air battle: %d bundles of cirrus 8 to 10 km up, %.2f strong (cover %.2f)."), Bundles, Strength, Sky.Sky.CoverLaid());
}

void AAirBattle::LayRainShafts()
{
	if (!State.IsValid() || State->Sky.Sky.bDeck || State->Board.bNight || State->Sky.Clouds.empty() || FParse::Param(FCommandLine::Get(), TEXT("TheaterNoRain")))
	{
		return;
	}
	const AirSky::Field& Sky = State->Sky;
	// (a heavy day's: none at 0.45 of cover, three at 0.55 and over; "-TheaterRain=1" asks for three whatever the day)
	double Rain = FMath::SmoothStep(0.45, 0.55, Sky.Sky.CoverLaid());
	float Asked = -1.0f;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterRain="), Asked) && Asked >= 0.0f)
	{
		Rain = FMath::Clamp(static_cast<double>(Asked), 0.0, 1.0);
	}
	const int32 Most = FMath::RoundToInt32(3.0 * Rain);
	if (Most <= 0)
	{
		return;
	}
	UMaterialInterface* Ink = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Highlight.M_Highlight"));
	if (!Ink)
	{
		return;
	}
	// Under the biggest clouds shown whole, 7 km and more from the target (its view stays clear), 5 km apart at least.
	TArray<TPair<double, int32>> Big;
	for (int32 Index = 0; Index < static_cast<int32>(Sky.Clouds.size()); ++Index)
	{
		const AirSky::Cloud& C = Sky.Clouds[static_cast<size_t>(Index)];
		if (C.bScrap)
		{
			continue;
		}
		const AirSky::Placed Here = Sky.Place(Index, Sky.TargetX, Sky.TargetY, AirSky::Vec(0.0, 0.0, 0.0));
		const double X = C.At.X + Here.Shift.X, Y = C.At.Y + Here.Shift.Y;
		if (Here.Show < 0.9 || Here.Squash < 0.9 || FMath::Square(X - Sky.TargetX) + FMath::Square(Y - Sky.TargetY) < FMath::Square(7000.0))
		{
			continue;
		}
		Big.Add(TPair<double, int32>(C.W * C.H, Index));
	}
	Big.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key > B.Key; });
	FRandomStream Roll(238 + static_cast<int32>(Sky.Base));
	TArray<FVector2D> Taken;
	TArray<FVector> Points;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FColor> Colours;
	const FVector2D Lee = FVector2D(AirSky::Wind.X, AirSky::Wind.Y).GetSafeNormal();
	// (down its height: its head inside the base, thickest a little under it, thinning to a mist at the ground; across
	// each of its four crossed sheets, none at the edges)
	const double Downs[] = { 0.0, 0.12, 0.45, 0.8, 1.0 };
	const double Thicks[] = { 0.55, 1.0, 0.9, 0.65, 0.2 };
	const double Acrosses[] = { -1.0, -0.5, 0.0, 0.5, 1.0 };
	const double Weights[] = { 0.0, 0.6, 1.0, 0.6, 0.0 };
	const double Peak = 0.16 * Rain;
	for (const TPair<double, int32>& Each : Big)
	{
		if (Taken.Num() >= Most)
		{
			break;
		}
		const AirSky::Cloud& C = Sky.Clouds[static_cast<size_t>(Each.Value)];
		const AirSky::Placed Here = Sky.Place(Each.Value, Sky.TargetX, Sky.TargetY, AirSky::Vec(0.0, 0.0, 0.0));
		const FVector2D Mid(C.At.X + Here.Shift.X, C.At.Y + Here.Shift.Y);
		bool bNear = false;
		for (const FVector2D& Other : Taken)
		{
			bNear = bNear || FVector2D::Distance(Mid, Other) < 5000.0;
		}
		if (bNear)
		{
			continue;
		}
		Taken.Add(Mid);
		const double Top = C.At.Z + Here.Lift + 100.0;
		const double Foot = Sky.Ground ? FMath::Max(0.0, Sky.Ground(Mid.X, Mid.Y)) : 0.0;
		const double Radius = FMath::Clamp(0.28 * C.W, 500.0, 2200.0);
		// (the rain lags behind its cloud as it falls into the slower air under it)
		const FVector2D Lag = -Lee * (0.22 * (Top - Foot));
		const double Turned = Roll.FRandRange(0.0f, 1.5707963f);
		for (int32 Sheet = 0; Sheet < 4; ++Sheet)
		{
			const double Turn = Turned + Sheet * UE_DOUBLE_PI / 4.0;
			const FVector2D Side(FMath::Cos(Turn), FMath::Sin(Turn));
			const int32 First = Points.Num();
			for (int32 Row = 0; Row < 5; ++Row)
			{
				const double Down = Downs[Row];
				const FVector2D Centre = Mid + Lag * Down;
				const double Width = Radius * (1.0 + 0.25 * Down);
				for (int32 Col = 0; Col < 5; ++Col)
				{
					const FVector2D P = Centre + Side * (Acrosses[Col] * Width);
					Points.Add(World(P.X, P.Y, Top - Down * (Top - Foot)));
					Normals.Add(FVector::UpVector);
					Colours.Add(FColor(255, 255, 255, static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(255.0 * Peak * Thicks[Row] * Weights[Col]), 0, 255))));
				}
			}
			for (int32 Row = 0; Row < 4; ++Row)
			{
				for (int32 Col = 0; Col < 4; ++Col)
				{
					const int32 A = First + Row * 5 + Col, B = A + 1, Cc = A + 6, D = A + 5;
					Triangles.Append({ A, B, Cc, A, Cc, D, A, Cc, B, A, D, Cc });
				}
			}
		}
	}
	if (Points.Num() == 0)
	{
		return;
	}
	RainShafts = NewObject<UProceduralMeshComponent>(this, TEXT("AirRainShafts"));
	RainShafts->bUseAsyncCooking = false;
	RainShafts->SetupAttachment(Root);
	RainShafts->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RainShafts->SetCastShadow(false);
	RainShafts->SetTranslucentSortPriority(-12);
	RainShafts->RegisterComponent();
	RainShafts->CreateMeshSection(0, Points, Triangles, Normals, TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>(), false);
	RainInk = UMaterialInstanceDynamic::Create(Ink, this);
	RainInk->SetScalarParameterValue(TEXT("Brightness"), 1.0f);
	RainInk->SetScalarParameterValue(TEXT("Opacity"), 1.0f);
	RainInk->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.42f, 0.44f, 0.47f, 1.0f));
	RainShafts->SetMaterial(0, RainInk);
	UE_LOG(LogTheater, Display, TEXT("Air battle: %d rain shafts under the heaviest clouds (cover %.2f)."), Taken.Num(), Sky.Sky.CoverLaid());
}

void AAirBattle::DeckSheetAt(const FVector& EyeWorld)
{
	if (!DeckSheet || !DeckSheetInk || !State.IsValid())
	{
		return;
	}
	const AirSky::Field& Sky = State->Sky;
	const FVector Floor = GetActorTransform().TransformPosition(World(0.0, 0.0, DeckSheetZ));
	DeckSheet->SetWorldLocation(FVector(EyeWorld.X, EyeWorld.Y, Floor.Z));
	// (its colour by where the eye is: over the tops, the deck's top far off, pale and a little shaded; under the base,
	// the base's grey, darker on a closed day; between, the one into the other)
	const double High = EyeWorld.Z / UnitsPerMetre;
	const double Over = FMath::Clamp((High - Sky.Base) / FMath::Max(1.0, Sky.Top - Sky.Base), 0.0, 1.0);
	DeckTopsAt(EyeWorld, Over);
	if (FMath::Abs(Over - DeckSheetShown) < 0.01)
	{
		return;
	}
	DeckSheetShown = Over;
	const double Closed = FMath::SmoothStep(0.85, 1.0, Sky.Sky.CoverLaid());
	const AirSky::Rgb Top = AirSky::SunSide.Mix(AirSky::ShadeSide, 0.18);
	const AirSky::Rgb Base = AirSky::BaseSide * (1.0 - 0.15 * Closed);
	const AirSky::Rgb Here = Base.Mix(Top, Over);
	DeckSheetInk->SetVectorParameterValue(TEXT("Tint"), FLinearColor(Here.R, Here.G, Here.B, 1.0f));
}

void AAirBattle::WeatherAt(const FVector& EyeWorld)
{
	// (how far under the deck the eye is, 0 at its top to 1 at its base: going down through it, the day greys)
	if (!State.IsValid())
	{
		return;
	}
	const AirSky::Field& Sky = State->Sky;
	const double High = EyeWorld.Z / UnitsPerMetre;
	const double Under = Sky.Sky.bDeck && Sky.Top > Sky.Base ? FMath::Clamp((Sky.Top - High) / (Sky.Top - Sky.Base), 0.0, 1.0) : 0.0;
	const AirSky::Lighting Day = AirSky::LightOf(Sky.Sky, Under);
	// (with the deck's shade on the key, the sun is taken away point by point under the deck, the eye's own height
	// no matter: the aircraft over it lit whole, the sea under it in shade but where a hole lets the sun through)
	WeatherSun = bDeckShade ? 1.0 : Day.Sun;
	WeatherSky = Day.Sky;
	// (the light from below: over the cloud tops, the share of the view down that is sunlit cloud, lit as the sun's
	// height lights it; under the base the dark sea or ground; "-TheaterBounce=1" scales it)
	static const double BounceStrength = []
	{
		float Asked = 1.0f;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterBounce="), Asked);
		return FMath::Clamp(static_cast<double>(Asked), 0.0, 4.0);
	}();
	const double OverTops = FMath::Clamp((High - Sky.Top) / 300.0, 0.0, 1.0);
	// (how bright a whole sunlit deck throws it, against the sky light's own: the sky's light on the tops and the sun's
	// by its height. A deck under a low sun still reads near white from above, 220 to 245 on Bremen's frames, and the
	// bellies over it read 38 to 41, about a third of the light they want, so a winter sun of 13 degrees gives 1 where
	// it gave 0.34; a high sun at most 1.4; the art director on the Mac's release 2 check, 19:32Z)
	const double SunUp = FMath::Clamp(0.55 + 2.0 * TowardSun().GetSafeNormal().Z, 0.6, 1.4);
	const double FromBelow = 0.06;
	// (none by night: a deck under the moon throws back next to nothing; the key under a deck is dimmed by night as by
	// day, an overcast night darker than a clear one)
	WeatherBounce = State->Board.bNight ? 0.0 : BounceStrength * (FromBelow + (SunUp * Sky.Sky.CoverLaid() - FromBelow) * OverTops);
	// The sky behind the smoke, for it to pale into (the effects kit's SetSky): the air kit's at the eye's height (greyer
	// as it goes down through a deck), the ground kit's under the deck, if there is one. Sent again only when it moves
	// by more than 3 of 255.
	const bool bSea = !State->Board.StageKey.empty() && !State->Board.Painted();
	const double Closed = Sky.Sky.bDeck ? Sky.Sky.CoverLaid() : 0.0;
	auto Send = [](FBattleEffects* Kit, const FLinearColor& Behind, FLinearColor& Sent, const TCHAR* Whose)
	{
		const float Moved = FMath::Max3(FMath::Abs(Behind.R - Sent.R), FMath::Abs(Behind.G - Sent.G), FMath::Abs(Behind.B - Sent.B));
		if (!Kit || Moved <= 3.0f / 255.0f)
		{
			return;
		}
		if (Sent.R < 0.0f || Moved > 20.0f / 255.0f)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: the %s smoke pales into the sky behind it, on screen %.0f, %.0f, %.0f."), Whose,
				255.0f * Behind.R, 255.0f * Behind.G, 255.0f * Behind.B);
		}
		Kit->SetSky(Behind);
		Sent = Behind;
	};
	Send(Effects.Get(), AirParts::SkyBehind(State->Board.bNight, bSea, Under * Closed), SmokeSkySent, TEXT("air's"));
	Send(GroundFx.Get(), AirParts::SkyBehind(State->Board.bNight, bSea, Closed), GroundSkySent, TEXT("ground's"));
}

void AAirBattle::HazeBandAt(const FVector& EyeWorld)
{
	if (!HazeBand || !HazeBandInk)
	{
		return;
	}
	const double U = UnitsPerMetre;
	const double High = EyeWorld.Z / U;
	const double Want = FMath::Clamp((High - HazeBandFrom) / (HazeBandFull - HazeBandFrom), 0.0, 1.0);
	if (FMath::Abs(Want - HazeBandShown) > 0.004)
	{
		HazeBandShown = Want;
		HazeBandInk->SetScalarParameterValue(TEXT("Opacity"), static_cast<float>(Want));
		HazeBand->SetVisibility(Want > 0.0);
	}
	if (Want <= 0.0)
	{
		return;
	}
	// (laid again when the eye has gone 250 m along or 100 m up or down: the edge's angle under the eye moves little)
	const FVector Moved = EyeWorld - HazeBandLaidAt;
	if (FVector2D(Moved.X, Moved.Y).Size() < 250.0 * U && FMath::Abs(Moved.Z) < 100.0 * U)
	{
		return;
	}
	HazeBandLaidAt = EyeWorld;
	HazeBand->SetWorldLocation(FVector(EyeWorld.X, EyeWorld.Y, 0.0));
	// Column by column round the eye: how far the sea's edge lies that way, and so how far under the level it shows
	// (Edge). The band stands at 0.6 of that distance, from the sea (Foot, under the edge, none of it there) up through
	// the edge (all of it from just under it to just over it) and thinning to none 7 degrees above it.
	struct FRow
	{
		double Over;  // degrees over the edge's angle (the first two rows are placed by the foot instead)
		uint8 Share;  // how much of the band
	};
	static const FRow Rows[] = { { 0.0, 0 }, { 0.0, 150 }, { -0.1, 255 }, { 0.4, 255 }, { 1.2, 180 }, { 2.2, 108 }, { 3.4, 52 }, { 5.0, 16 }, { 7.0, 0 } };
	const int32 RowCount = UE_ARRAY_COUNT(Rows);
	const int32 Around = 64;
	const double Ex = EyeWorld.X - SeaMiddle.X, Ey = EyeWorld.Y - SeaMiddle.Y;
	TArray<FVector> Points;
	TArray<FColor> Colours;
	Points.Reserve(Around * RowCount);
	Colours.Reserve(Around * RowCount);
	for (int32 K = 0; K < Around; ++K)
	{
		const double Round = 2.0 * UE_DOUBLE_PI * K / Around;
		const double Dx = FMath::Cos(Round), Dy = FMath::Sin(Round);
		// (the way out of the square from the eye: the nearer of its two sides that way)
		double Out = 1e18;
		if (FMath::Abs(Dx) > 1e-9)
		{
			Out = FMath::Min(Out, ((Dx > 0.0 ? SeaHalf : -SeaHalf) - Ex) / Dx);
		}
		if (FMath::Abs(Dy) > 1e-9)
		{
			Out = FMath::Min(Out, ((Dy > 0.0 ? SeaHalf : -SeaHalf) - Ey) / Dy);
		}
		const double Far = FMath::Max(Out, 20000.0 * U) / U; // metres
		const double Stand = 0.6 * Far;
		const double Edge = -FMath::Atan2(FMath::Max(High, 1.0), Far);
		const double Foot = -FMath::Atan2(FMath::Max(High, 1.0), Stand);
		for (int32 R = 0; R < RowCount; ++R)
		{
			double Angle = Edge + FMath::DegreesToRadians(Rows[R].Over);
			if (R == 0)
			{
				Angle = Foot;
			}
			else if (R == 1)
			{
				Angle = 0.5 * (Foot + Edge + FMath::DegreesToRadians(Rows[2].Over));
			}
			const double Z = FMath::Max(0.0, High + Stand * FMath::Tan(Angle));
			Points.Add(FVector(Dx * Stand * U, Dy * Stand * U, Z * U));
			Colours.Add(FColor(255, 255, 255, Rows[R].Share));
		}
	}
	if (HazeBand->GetNumSections() == 0)
	{
		TArray<int32> Triangles;
		Triangles.Reserve(Around * (RowCount - 1) * 12);
		for (int32 K = 0; K < Around; ++K)
		{
			const int32 K2 = (K + 1) % Around;
			for (int32 R = 0; R + 1 < RowCount; ++R)
			{
				const int32 A = K * RowCount + R, B = K2 * RowCount + R, C = K2 * RowCount + R + 1, D = K * RowCount + R + 1;
				// (both ways round: the band is seen from inside, whichever way the engine takes as its face)
				Triangles.Append({ A, B, C, A, C, D, A, C, B, A, D, C });
			}
		}
		TArray<FVector> Normals;
		Normals.Init(FVector::UpVector, Points.Num());
		HazeBand->CreateMeshSection(0, Points, Triangles, Normals, TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>(), false);
		HazeBand->SetMaterial(0, HazeBandInk);
	}
	else
	{
		HazeBand->UpdateMeshSection(0, Points, TArray<FVector>(), TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>());
	}
}

void AAirBattle::DrawSky()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_DrawSky);
	THEATER_SPEED_SCOPE(AirSky);
	if (!Clouds || !Eye || !State.IsValid())
	{
		return;
	}
	FAirBattleState& S = *State;
	// The wind's carry (the battle's wind, as the effects kit is given it), on the air clock, so cumulus drift as the
	// smoke does (a deck stays where it was laid).
	const AirSky::Vec Drift = S.Sky.DriftAt(S.Show.AirNow());
	Clouds->SetRelativeLocation(WorldVector(Drift.X, Drift.Y, 0.0));
	if (NearClouds)
	{
		NearClouds->SetRelativeLocation(WorldVector(Drift.X, Drift.Y, 0.0));
	}
	if (CloudShadows)
	{
		CloudShadows->SetRelativeLocation(WorldVector(Drift.X, Drift.Y, 0.0));
	}
	if (RainShafts)
	{
		RainShafts->SetRelativeLocation(WorldVector(Drift.X, Drift.Y, 0.0));
	}
	const FVector At = Eye->GetActorLocation() / UnitsPerMetre;
	const AirSky::Vec Seen(At.Y, At.X, At.Z);
	// See-through things are drawn one after another, not by depth. Seen from over the clouds' base, the ground's bursts
	// and fires lie under every cloud between, and the air fight over them; seen from under, the air fight (all of it
	// over the base: what is under it is the ground kit's) lies behind every cloud between, a gap showing it, and the
	// ground's over both (the pre-check, 19 November 13:07Z: tracer, flak and smoke showed in front of the clouds that
	// hid their aircraft). The base under the eye is the one the kits are split at (KitAt), with 50 m either side
	// before the order turns, so it does not flicker.
	const double UnderEye = S.Show.Ground ? S.Show.Ground(Seen.X, Seen.Y) : 0.0;
	const double EyeBase = FMath::Max(S.Sky.Base, UnderEye + 300.0) + (SkyOrder == 1 ? -50.0 : SkyOrder == 2 ? 50.0 : 0.0);
	const int32 Want = Seen.Z > EyeBase ? 1 : 2;
	if (Want != SkyOrder)
	{
		SkyOrder = Want;
		Clouds->SetTranslucentSortPriority(Want == 1 ? -10 : -20);
		// (the near clouds just after the far ones, before the kit drawn over them)
		if (NearClouds)
		{
			NearClouds->SetTranslucentSortPriority(Want == 1 ? -5 : -15);
		}
		if (GroundFxMesh.IsValid())
		{
			GroundFxMesh->SetTranslucentSortPriority(Want == 1 ? -20 : -10);
		}
		if (AirFxMesh.IsValid())
		{
			AirFxMesh->SetTranslucentSortPriority(Want == 1 ? 0 : -30);
		}
		// (a rain shaft is under the base, as the ground's kit: under the clouds seen from over them, over them from under)
		if (RainShafts)
		{
			RainShafts->SetTranslucentSortPriority(Want == 1 ? -21 : -12);
		}
		// (the airscrews' discs and haze, the row "flyPropSpin" or "flyPropBlur" on, with the air fight's)
		if (State && (State->PropSpinOn == 1 || State->PropBlurOn == 1))
		{
			ResortScrews();
		}
		// (and the near soft discs of "flyPropSoft" with the other two off)
		else if (State && State->PropSoftOn == 1)
		{
			ResortScrews();
		}
		// (and the near film discs of "flyPropFilm" with the other three off)
		else if (State && State->PropFilmOn == 1)
		{
			ResortScrews();
		}
	}
	// Turned to the eye as far as it has moved: the near room as often as its puffs' turn shows, the far room (most of
	// the points) and the shadows only when the eye has moved far enough for a far puff's turn to show (AirSky::Rooms).
	// Before, all of it, 132,000 points, was sent 9 to 16 times a second: the builder's Mac run of 19 November, Midway's
	// stutter.
	// And painted aside (round 11): this thread asks the rooms what the eye's move needs (Wants); the painting, and the
	// points made over for the engine (SkyFill), are done on the engine's pool of threads while the frame goes on, and
	// the frame they are done this thread sends them (SkySend), all it does of a turn now. A far turn painted here was
	// most of Midway's slowest frame each five seconds (build 1758: 24 ms at the middle, 35 at the ninetieth). A turn
	// so shows a frame or a few late, a steady lag of the eye's move (2.5 m a frame at 150 m/s); when the eye jumps more
	// than SkyCut in a frame, and SkyCutJump times its last frame's move (a cut, not a glide), the sky is turned at once,
	// here, as before, the cut hiding it.
	// "-TheaterSkyAtOnce" turns it here always.
	const FLinearColor Hour = CloudLight(); // (white by day, dim by night, dimmer yet under the night's own lens)
	const AirSky::Rgb Light(Hour.R, Hour.G, Hour.B);
	const AirSky::Vec Sun = S.SkyPlace.Sun;
	const FVector EyeNow(Seen.X, Seen.Y, Seen.Z);
	const double Step = FVector::Dist(EyeNow, SkyEyeWas);
	const bool bCut = Step > SkyCut && (Step > SkyCutJump * SkyStepWas || Step > SkyCutFar);
	if (bCut)
	{
		// (every cut the sky sees is told to the renderer too: the flyover's shots, the pictures, the strategy camera's jumps)
		AirParts::TellCut(GetWorld());
	}
	// (a turn painted aside stands on the picture while the eye goes on a few frames: the painters fade a puff by the
	// lens along that way (AirSky's SetSweep), so that in a glide of hundreds of metres a frame none shows as a disc
	// across the lens. The way's length: SkySweep frames of the lesser of this frame's step and the last one's, so one
	// long frame does not stretch it; none at a cut. The pre-check, round 12)
	const FVector Ahead = bCut ? FVector::ZeroVector : (EyeNow - SkyEyeWas).GetSafeNormal() * (FMath::Min(Step, SkyStepWas) * SkySweep);
	SkyEyeWas = EyeNow;
	SkyStepWas = Step;
	double ThisFrame = 0.0; // (what the sky cost this thread this frame)
	if (bSkyChip && S.SkyChip)
	{
		// GS6: turned on the graphics chip, for the eye as it is each frame (no turn painted aside, none late, no sweep):
		// here only the table laid again when the puffs' order has gone stale, and the shadows painted alone when the
		// far room would have painted them.
		AirSky::Chip& Laid = *S.SkyChip;
		UTexture2D* Picture = CloudTable.Get();
		if (Picture && Laid.Wants(Seen, Drift))
		{
			const double Began = FPlatformTime::Seconds();
			Laid.Lay(S.SkyAside, Seen, Drift, Sun, Light);
			AirParts::SendTable(Picture, Laid.Table(), Laid.RowsUsed());
			++SkyLays;
			SkyLayBytes += static_cast<double>(FMath::Min(Laid.RowsUsed(), Picture->GetSizeY())) * AirSky::Chip::Wide * 16.0;
			const double Took = FPlatformTime::Seconds() - Began;
			SkyPaintSeconds += Took;
			ThisFrame += Took;
		}
		if (CloudShadows && S.SkyShade.Stale(Seen, Drift))
		{
			const double Began = FPlatformTime::Seconds();
			std::vector<AirSky::Vec> NoPoints;
			std::vector<uint8_t> NoRgba;
			AirSky::Rooms& SkyRooms = S.SkyRooms;
			S.SkyShade.Paint(S.SkyAside, Seen, Drift, Sun, Light, NoPoints, NoRgba, &SkyRooms.Shadows, &SkyRooms.ShadowRgba, nullptr);
			const int32 Shown = FMath::Min3(ShadowPoints.Num(), ShadowColours.Num(), static_cast<int32>(FMath::Min(SkyRooms.Shadows.size(), SkyRooms.ShadowRgba.size() / 4)));
			for (int32 Index = 0; Index < Shown; ++Index)
			{
				const AirSky::Vec& P = SkyRooms.Shadows[static_cast<size_t>(Index)];
				ShadowPoints[Index] = World(P.X, P.Y, P.Z);
				const size_t C = static_cast<size_t>(Index) * 4;
				ShadowColours[Index] = FColor(SkyRooms.ShadowRgba[C], SkyRooms.ShadowRgba[C + 1], SkyRooms.ShadowRgba[C + 2], SkyRooms.ShadowRgba[C + 3]);
			}
			if (ShadowPoints.Num() > 0)
			{
				CloudShadows->UpdateMeshSection(0, ShadowPoints, TArray<FVector>(), TArray<FVector2D>(), ShadowColours, TArray<FProcMeshTangent>());
			}
			++SkyShadePaints;
			const double Took = FPlatformTime::Seconds() - Began;
			SkySendSeconds += Took;
			ThisFrame += Took;
		}
		SkySlowest = FMath::Max(SkySlowest, ThisFrame);
		// (the sky's clock, in the log every 5 s: the table's lays and what they cost this thread and sent, the shadows'
		// paints and what they cost, the most the sky cost this thread in a frame; the chip's own share is the GPU's)
		const double Done = FPlatformTime::Seconds();
		if (SkyClockAt < 0.0)
		{
			SkyClockAt = Done;
		}
		else if (Done - SkyClockAt >= 5.0)
		{
			UE_LOG(LogTheater, Log, TEXT("Air battle sky, %.1f s, on the graphics chip: %d table lays, %.2f ms a lay, %.2f MB sent; %d shadow paints, %.2f ms a paint; the slowest %.2f ms (this thread's most in a frame); %d puffs laid, the nearest %.0f m off, laid again past %.1f m.%s"),
				Done - SkyClockAt, SkyLays, SkyLays > 0 ? SkyPaintSeconds * 1000.0 / SkyLays : 0.0, SkyLayBytes / 1.0e6, SkyShadePaints,
				SkyShadePaints > 0 ? SkySendSeconds * 1000.0 / SkyShadePaints : 0.0, SkySlowest * 1000.0, Laid.Laid(), Laid.Nearest(), Laid.Slack(), *SteadyEyeSky(S, Distance, StrategyAway));
			SkyLays = 0;
			SkyShadePaints = 0;
			SkyLayBytes = 0.0;
			SkyPaintSeconds = 0.0;
			SkySendSeconds = 0.0;
			SkySlowest = 0.0;
			SkyClockAt = Done;
		}
		return;
	}
	auto Count = [this](int32 What, double PaintSeconds, double SendSeconds)
	{
		(What == static_cast<int32>(AirSky::Rooms::Sent::Both) ? SkyBothTurns : SkyNearTurns) += 1;
		SkyPaintSeconds += PaintSeconds;
		SkySendSeconds += SendSeconds;
	};
	// (a turn painted aside and done: sent; one still painting waits for a later frame, but at a cut its painting is
	// finished here and sent, so that every turn painted is sent, and the rooms' line and their meshes stay one)
	if (SkyTurning.IsValid())
	{
		if (SkyTurning.IsReady() || bCut)
		{
			const double Began = FPlatformTime::Seconds();
			SkyTurning.Wait();
			SkyTurning = TFuture<void>();
			const double Waited = FPlatformTime::Seconds() - Began;
			const double Sending = SkySend(SkyTurningWhat);
			ThisFrame += Waited + Sending;
			Count(SkyTurningWhat, SkyTurningSeconds, Sending);
		}
		else
		{
			++SkyLate;
		}
	}
	if (!SkyTurning.IsValid())
	{
		AirSky::Rooms& SkyRooms = S.SkyRooms;
		const AirSky::Rooms::Sent What = SkyRooms.Wants(Seen, Drift);
		const int32 WhatNumber = static_cast<int32>(What);
		if (What != AirSky::Rooms::Sent::None && (bSkyAtOnce || bCut))
		{
			const double Began = FPlatformTime::Seconds();
			SkyRooms.SetSweep(AirSky::Vec(0.0, 0.0, 0.0));
			SkyRooms.Paint(What, S.SkyAside, Seen, Drift, Sun, Light);
			SkyFill(S, WhatNumber);
			const double Painted = FPlatformTime::Seconds() - Began;
			const double Sending = SkySend(WhatNumber);
			ThisFrame += Painted + Sending;
			Count(WhatNumber, Painted, Sending);
			++SkyAtOnce;
		}
		else if (What != AirSky::Rooms::Sent::None)
		{
			// (the state is held for the turn's length; the actor's points it writes are waited for in EndPlay and LaySky)
			SkyTurningWhat = WhatNumber;
			SkyRooms.SetSweep(AirSky::Vec(Ahead.X, Ahead.Y, Ahead.Z));
			SkyTurning = Async(EAsyncExecution::ThreadPool, [this, Keep = State, What, WhatNumber, Seen, Drift, Sun, Light]()
			{
				const double Began = FPlatformTime::Seconds();
				Keep->SkyRooms.Paint(What, Keep->SkyAside, Seen, Drift, Sun, Light);
				SkyFill(*Keep, WhatNumber);
				SkyTurningSeconds = FPlatformTime::Seconds() - Began;
			});
		}
	}
	SkySlowest = FMath::Max(SkySlowest, ThisFrame);
	// (the sky's clock, in the log every 5 s: how often each room turned, what painting a turn cost (on the pool's
	// thread, or here when turned at once) and what sending it cost this thread, the most it cost this thread in a frame,
	// how many turns were painted at once, and how many frames a turn was still painting; the render thread's share of
	// a send is not in it)
	const double Done = FPlatformTime::Seconds();
	if (SkyClockAt < 0.0)
	{
		SkyClockAt = Done;
	}
	else if (Done - SkyClockAt >= 5.0)
	{
		const int32 Turns = FMath::Max(1, SkyNearTurns + SkyBothTurns);
		UE_LOG(LogTheater, Log, TEXT("Air battle sky, %.1f s: %d near turns, %d far; painting %.2f ms a turn (%s), sending %.2f ms, the slowest %.2f ms (this thread's most in a frame); %d at once, %d frames a turn still painting; the rooms' line %.0f m.%s"),
			Done - SkyClockAt, SkyNearTurns, SkyBothTurns, SkyPaintSeconds * 1000.0 / Turns, bSkyAtOnce ? TEXT("here") : TEXT("aside"), SkySendSeconds * 1000.0 / Turns,
			SkySlowest * 1000.0, SkyAtOnce, SkyLate, SkyLine, *SteadyEyeSky(S, Distance, StrategyAway));
		SkyNearTurns = 0;
		SkyBothTurns = 0;
		SkyAtOnce = 0;
		SkyLate = 0;
		SkyPaintSeconds = 0.0;
		SkySendSeconds = 0.0;
		SkySlowest = 0.0;
		SkyClockAt = Done;
	}
}

void AAirBattle::SkyFill(FAirBattleState& S, int32 What)
{
	// (on whichever thread painted the turn: the points into the engine's frame, the colours as they are, linear already)
	auto Fill = [this](const std::vector<AirSky::Vec>& From, const std::vector<uint8_t>& FromRgba, TArray<FVector>& Points, TArray<FColor>& Colours)
	{
		const int32 Count = FMath::Min3(Points.Num(), Colours.Num(), static_cast<int32>(FMath::Min(From.size(), FromRgba.size() / 4)));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const AirSky::Vec& P = From[static_cast<size_t>(Index)];
			Points[Index] = World(P.X, P.Y, P.Z);
			const size_t C = static_cast<size_t>(Index) * 4;
			Colours[Index] = FColor(FromRgba[C], FromRgba[C + 1], FromRgba[C + 2], FromRgba[C + 3]);
		}
	};
	AirSky::Rooms& SkyRooms = S.SkyRooms;
	if (What == static_cast<int32>(AirSky::Rooms::Sent::None))
	{
		return;
	}
	Fill(SkyRooms.NearPoints, SkyRooms.NearRgba, NearCloudPoints, NearCloudColours);
	if (bCloudShapes)
	{
		AirParts::SheetPlaces(SkyRooms.NearUvs, NearCloudPlaces, NearCloudWays, NearCloudPoints.Num());
	}
	if (What == static_cast<int32>(AirSky::Rooms::Sent::Both))
	{
		Fill(SkyRooms.FarPoints, SkyRooms.FarRgba, CloudPoints, CloudColours);
		if (bCloudShapes)
		{
			AirParts::SheetPlaces(SkyRooms.FarUvs, CloudPlaces, CloudWays, CloudPoints.Num());
		}
		Fill(SkyRooms.Shadows, SkyRooms.ShadowRgba, ShadowPoints, ShadowColours);
	}
}

double AAirBattle::SkySend(int32 What)
{
	// (this thread only, the turn painted and filled: each room's points and colours to its mesh)
	const double Began = FPlatformTime::Seconds();
	auto Send = [](UProceduralMeshComponent* Mesh, const TArray<FVector>& Points, const TArray<FColor>& Colours, const TArray<FVector2D>* Places, const TArray<FVector2D>* Ways)
	{
		if (Mesh && Points.Num() > 0)
		{
			if (Places && Ways && Places->Num() == Points.Num() && Ways->Num() == Points.Num())
			{
				Mesh->UpdateMeshSection(0, Points, TArray<FVector>(), *Places, *Ways, TArray<FVector2D>(), TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>());
			}
			else
			{
				Mesh->UpdateMeshSection(0, Points, TArray<FVector>(), TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>());
			}
		}
	};
	if (What != static_cast<int32>(AirSky::Rooms::Sent::None))
	{
		Send(NearClouds, NearCloudPoints, NearCloudColours, bCloudShapes ? &NearCloudPlaces : nullptr, bCloudShapes ? &NearCloudWays : nullptr);
	}
	if (What == static_cast<int32>(AirSky::Rooms::Sent::Both))
	{
		Send(Clouds, CloudPoints, CloudColours, bCloudShapes ? &CloudPlaces : nullptr, bCloudShapes ? &CloudWays : nullptr);
		Send(CloudShadows, ShadowPoints, ShadowColours, nullptr, nullptr);
	}
	// (the rooms are this thread's again: the line, for the log)
	if (State.IsValid())
	{
		SkyLine = State->SkyRooms.Line();
	}
	return FPlatformTime::Seconds() - Began;
}

void AAirBattle::SkyFinish(bool bSend)
{
	// (a turn painted aside writes this actor's points and reads the stage's ground: finished before either goes)
	if (SkyTurning.IsValid())
	{
		SkyTurning.Wait();
		SkyTurning = TFuture<void>();
		if (bSend)
		{
			SkySend(SkyTurningWhat);
		}
	}
}

FBattleEffects* AAirBattle::KitAt(const FVector& WorldAt, const FBattleEffects* InNow) const
{
	FBattleEffects* const Air = Effects ? Effects.Get() : GroundFx.Get();
	if (!GroundFx || !Clouds || !State.IsValid())
	{
		return Air;
	}
	// (under the clouds' base as drawn there, with the clouds drawn: the ground's kit, drawn under them when the eye is
	// over them; a cloud is lifted to 300 m over the ground under it)
	const FAirBattleState& S = *State;
	const double X = WorldAt.Y / UnitsPerMetre, Y = WorldAt.X / UnitsPerMetre, Z = WorldAt.Z / UnitsPerMetre;
	const double Floor = S.Show.Ground ? S.Show.Ground(X, Y) : 0.0;
	const double Base = FMath::Max(S.Sky.Base, Floor + 300.0);
	const double Margin = InNow == GroundFx.Get() ? 50.0 : InNow == Air ? -50.0 : 0.0;
	return Z < Base + Margin ? GroundFx.Get() : Air;
}

bool AAirBattle::HandTrail(FTrailOn& On, FBattleEffects& To, double Now, int32 Key, const FVector& At, const FVector& Velocity)
{
	// (the Mac's Midway of 25 December: every aircraft that went down in smoke left a gap in it 510 m up, at the clouds' base,
	// a square end on either side. The lengths that hang on in the one kit ended at the last of them, up to 100 m short of
	// where she passed, and the other kit's began anew)
	static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldTrailEnds"));
	const TheaterFx::Battle::Handover Is = bOld || !On.Kit ? TheaterFx::Battle::Handover::No : To.TrailTake(*On.Kit, Now, Key, At, Velocity);
	if (Is != TheaterFx::Battle::Handover::Yes)
	{
		return Is == TheaterFx::Battle::Handover::Soon; // (still in the kit it was in, and moved on there)
	}
	On.From = On.Kit;
	On.Kit = &To;
	if (++TrailsHanded == 1)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: a trail of smoke passes the clouds' base and goes on in the kit under it as one line (-TheaterAirOldTrailEnds: with a gap, as before)."));
	}
	return true;
}

FBattleEffects* AAirBattle::GroundKit() const
{
	if (GroundFx && Clouds)
	{
		return GroundFx.Get();
	}
	return Effects ? Effects.Get() : GroundFx.Get();
}

void AAirBattle::NoteFuelBall(const FVector& At, double AcrossMetres)
{
	FFuelBallNear& Ball = BallsNear.AddDefaulted_GetRef();
	Ball.At = At;
	Ball.Reach = 2.0 * AcrossMetres * UnitsPerMetre;
	Ball.Born = State.IsValid() ? State->Show.AirNow() : 0.0;
}

bool AAirBattle::WreckBurns(FBattleEffects* Kit, double Now, const AirShow::Fx& E, const FVector& At, const FString& Struck)
{
	FAirBattleState& S = *State;
	const bool bPlane = E.What == "plane", bBelly = E.What == "belly", bWater = Struck == TEXT("water");
	const bool bBig = bPlane && E.Size >= 18.0;
	const FString Kind = bBelly ? TEXT("belly") : bPlane ? (bWater ? TEXT("water") : TEXT("plane")) : E.Size >= 8.0 ? TEXT("piece") : TEXT("scrap");
	if (!S.bRealCrash || !Kit || Kit != GroundFx.Get() || !Kit->HasAirCrash(Kind))
	{
		return false;
	}
	if (bWater && E.Kind == AirShow::FxKind::Crash)
	{
		// (a river, which the flight core takes for dry land: a column of water and its bed, as a bomb's there)
		Kit->ShellOfSize(At, S.bFilmWater && S.bRiverMud && E.Size >= 8.0 ? TEXT("river_bomb") : E.Size >= 8.0 ? TEXT("bomb250") : TEXT("light"), TEXT("water"));
		if (!bPlane)
		{
			return true;
		}
	}
	// (no more than eight heavies and six smaller wrecks burn at once, their own numbers from 151000 and 151100: the next one
	// puts the oldest one's flames out, and its smoke stands on as long as smoke does. On land a heavy burns for the rest of
	// most raids; on the sea what floats is gone in a minute)
	const int32 Id = bBig ? 151000 + S.WrecksBig++ % 8 : 151100 + S.WrecksSmall % 6;
	S.WrecksSmall += !bBig && Kind != TEXT("belly") && Kind != TEXT("scrap") ? 1 : 0;
	const double Burns = bWater ? (bBig ? 70.0 : 40.0) : bBig ? 240.0 : bPlane ? 110.0 : 45.0;
	Kit->AirCrash(Id, At, static_cast<float>(E.Size), WorldVector(E.Vel.X, E.Vel.Y, E.Vel.Z), Struck, Kind, Now + Burns);
	if (bPlane)
	{
		// (rule 13, the eye keeps out of a living ball: these roll on along her way and climb)
		NoteFuelBall(At, FMath::Clamp(E.Size * 1.3, 18.0, 45.0));
		if (!bWater)
		{
			ScarLand(E.At.X, E.At.Y, 250.0 * FMath::Pow(E.Size / 20.0, 3.0));
		}
	}
	return true;
}

double AAirBattle::IntoFuelBall(const FVector& At, double Extra) const
{
	double Most = -1e12;
	for (const FFuelBallNear& Ball : BallsNear)
	{
		Most = FMath::Max(Most, Ball.Reach + Extra - FVector::Dist(At, Ball.At));
	}
	return Most;
}

FVector AAirBattle::World(double X, double Y, double Z) const
{
	return FVector(Y * UnitsPerMetre, X * UnitsPerMetre, Z * UnitsPerMetre);
}

FVector AAirBattle::WorldVector(double X, double Y, double Z) const
{
	return FVector(Y * UnitsPerMetre, X * UnitsPerMetre, Z * UnitsPerMetre);
}

void AAirBattle::CrewsToStations()
{
	// (the row "flyCrewStations"; Battle/ShipCrewStations.h. A fleet is warned far off, one surprised at anchor, its guns not
	// manned yet, when they are over it; and the first of her own guns to fire calls them too: ShipCrew::Crew::Call)
	constexpr double Warned = 7000.0, Surprised = 1500.0;
	FAirBattleState& S = *State;
	if (!S.bCrewStations || !Stage)
	{
		return;
	}
	for (const AirShow::Ship& Ship : S.Show.Ships())
	{
		if (S.CrewsRung.Contains(Ship.Id) || !Stage->HasCrew(Ship.Id))
		{
			continue;
		}
		const double Reach = Ship.Manned < 0.5 ? Surprised : Warned;
		for (const AirShow::PlaneOut& Plane : S.Show.Planes())
		{
			if (Plane.Side != Ship.Side && Plane.bShown && !Plane.bFalling && !Plane.bOnGround && std::hypot(Plane.At.X - Ship.At.X, Plane.At.Y - Ship.At.Y) < Reach)
			{
				S.CrewsRung.Add(Ship.Id);
				Stage->CrewStations(Ship.Id, S.Show.AirNow());
				break;
			}
		}
	}
}

void AAirBattle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!PendingReplay.IsEmpty())
	{
		if (GetWorld() && GetWorld()->GetTimeSeconds() > 2.0)
		{
			const FString Key = PendingReplay;
			PendingReplay.Empty();
			BeginReplay(Key);
		}
		return;
	}
	KeepTheTableHidden();
	if (LandPainting.IsValid() && LandPainting.IsReady())
	{
		LandPainting.Wait();
		LandPainting = TFuture<void>();
		LayLand();
	}
	// (1.5.1: nothing moves while the opening is held behind its black frame, WarmTick)
	const bool bHeld = bBegun && State.IsValid() && State->bWarming;
	double Real = bHeld ? 0.0 : FMath::Clamp(static_cast<double>(DeltaSeconds), 0.0, 0.1);
	// (the raid camera's row on, in a picture run only (-TheaterAirBattleShots): the two frames after a picture is asked
	// for have their step held to a sixtieth of a second, so that the stall of the picture's taking, in whichever of the
	// two it lands, does not throw the battle and the camera forward a tenth of a second at once (x10 before the meeting,
	// a whole battle second). Not yet seen on the Mac)
	if (!ShotFolder.IsEmpty() && bBegun && State.IsValid() && State->Show.Smooth() && State->bSteadyEye)
	{
		FAirBattleState& Held = *State;
		if (Held.ShotsSeen < 0)
		{
			Held.ShotsSeen = ShotsTaken;
		}
		if (ShotsTaken != Held.ShotsSeen)
		{
			Held.ShotsSeen = ShotsTaken;
			Held.ShotHold = 2;
		}
		if (Held.ShotHold > 0)
		{
			Real = FMath::Min(Real, 1.0 / 60.0);
			--Held.ShotHold;
		}
	}
	RealT += Real;
	if (QuitAt >= 0.0 && RealT >= QuitAt)
	{
		QuitAt = -1.0;
		UE_LOG(LogTheater, Display, TEXT("Air battle: %d pictures taken; quitting."), ShotsTaken);
		if (APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
		{
			UKismetSystemLibrary::QuitGame(this, Controller, EQuitPreference::Quit, false);
		}
		FPlatformMisc::RequestExit(false);
		return;
	}
	if (!bBegun || !State.IsValid())
	{
		return;
	}
	THEATER_SPEED_SCOPE(AirTick); // (the speed thread, 26 December 2026: the whole scene's own frame, and its parts below by name)
	FAirBattleState& S = *State;
	// (1.5.1) The opening held: the frames watched while the black stands; then the black eased off over the flyover's
	// first half second (at once where no flyover runs).
	if (S.bWarming)
	{
		WarmTick(DeltaSeconds);
	}
	else if (S.Curtain > 0.0)
	{
		S.Curtain = S.bFlying ? FMath::Max(0.0, S.Curtain - FMath::Clamp(static_cast<double>(DeltaSeconds), 0.0, 0.1) / AirParts::CurtainFade) : 0.0;
	}
	// The screen's clock: x1 is real time; the run-up and the run home at x10; held while a question stands or the card is up.
	S.Clock.bQuestion = S.Question != 0 || S.bCard;
	S.Clock.bFlyover = S.bFlying;
	if (FilmCuts())
	{
		S.Clock.bFlyover = false; // (the row "flyStraightIn": its last quarter second is the black coming down)
	}
	// (and at the player's pace while the strike is on and 5 s after, so the bombs and the dives are seen at the
	// battle's own pace: the flight core's Show::StrikeOn, the realism audit's 4.2)
	// (and while the last look back at the burning city is on, the row "flyCityBurns")
	// (and while the attacks on ships are filmed, the row "flyShipFilm")
	// (and while the bomb run's eye stays for the fires, AIR-SCENE.md item 163)
	// (a stream by night bombs one by one for a minute: once the eye has shown enough of it, the last sticks hold nothing up)
	S.Clock.bStrike = (S.Show.StrikeOn() && !S.BombEye.Enough()) || S.LookBack.On() || S.ShipFilm.On() || S.BombEye.Stays();
	S.Clock.bStrike = S.Clock.bStrike || S.BailFilm.On(); // (and while a crew that bails out is filmed, the row "flyBailFilm")
	S.Clock.bStrike = S.Clock.bStrike || S.ClashFilm.On(); // (and while the first attack is, the row "flyClashFilm")
	S.Clock.bStrike = S.Clock.bStrike || S.CrashFilm.On(); // (and while a collision is, the row "flyCrashFilm")
	S.Clock.bStrike = S.Clock.bStrike || S.bLookWaits; // (and while the last look back waits a moment, the row "flyRoam")
	S.Clock.bPass = PassGoesOn(); // (the row "flyNextMoment": N where all is quiet; off, never)
	S.Clock.bLights = S.Desk.AtTheLights(); // (the run-up ends at the target's lights, by day at its guns, where no fighter has met the raid)
	double Clocked = S.Clock.Step(Real, S.Desk.Head(), S.Board.Scale, S.ClockTag);
	// (and run on, up to three times the player's pace, while there is nothing to see but the bombs' fall, or the fires after
	// the last of them: never as they burst; 1 with no bombs ridden down)
	Clocked *= S.BombEye.Quicken(S.Clock.AirPace(), Real);
	if (S.BombEye.Quick() && Clocked > 0.0)
	{
		S.ClockTag = S.BombEye.Stays() ? "THE TARGET BURNS" : "THE BOMBS FALL";
	}
	if (S.LookBack.On() && Clocked > 0.0)
	{
		S.ClockTag = "THE TARGET BURNS BEHIND THEM";
	}
	else if (S.ShipFilm.On() && Clocked > 0.0)
	{
		S.ClockTag = ShipFilmTag();
	}
	else if (S.BailFilm.On() && Clocked > 0.0)
	{
		S.ClockTag = "THE CREW BAILS OUT";
	}
	else if (S.ClashFilm.On() && Clocked > 0.0)
	{
		S.ClockTag = "THE FIGHTERS ATTACK";
	}
	else if (S.CrashFilm.On() && Clocked > 0.0)
	{
		S.ClockTag = CrashFilmTag();
	}
	// (the row "flyTimeCut", Brian, 22 December 2026: "the bombers are still flying to fast past the clouds": the clock's
	// own fast run, until the formations meet and on the way home, is flown behind a black and never seen: AirDesk::TimeCut.
	// While the black stands or moves nothing is eased, the pace taken at once as off a hold; off, as it was)
	const bool bCutWas = S.bTimeCut && S.Cut.Running();
	const double Asked = S.bTimeCut ? S.Cut.Step(Clocked, S.Clock.PlayerRun(), S.Clock.FastShare(), S.Clock.Home(), Real, S.Board.Scale) : Clocked;
	if (bCutWas && !S.Cut.Running())
	{
		// (for the Mac: in a live battle the hidden run asks four times the rules' work a frame; how long the black stood)
		UE_LOG(LogTheater, Display, TEXT("Air battle: a cut ends: %.1f air minutes flown behind the black in %.1f real seconds"), S.Cut.AirPassed() / 60.0, S.Cut.Took());
	}
	if (S.bTimeCut && S.Cut.Cover() > 0.0)
	{
		S.Pace.Step(0.0, Real);
		if (S.Cut.Running())
		{
			S.ClockTag = S.Cut.Says();
		}
	}
	FilmStep(); // (the row "flyStraightIn": the film put away under the black; off, nothing)
	// (the row "flyPaceEase", Brian's item 14: the pace eased between the clock's speeds, never a twentyfold step between two
	// frames as the formations meet or the fight winds down: AirDesk::PaceEase; off, as it was)
	const double Run = S.bPaceEase ? S.Pace.Step(Asked, Real) : Asked;
	const double End = S.bReplay ? S.Recording.Views.back().Head.T : 1e18;
	S.BattleT = FMath::Min(End, S.BattleT + Run);
	Feed();
	if (!S.bReplay)
	{
		S.BattleT = FMath::Min(S.BattleT, S.FedT);
	}
	// (release 1.5: never a raid with no way out) The rules failing every tick for 2 s: the raid stops where it stands and
	// the note says so; 4 s on, the scene closes as CONTINUE closes it, with nothing booked (WayOut). Wall-clock seconds,
	// so a slow failing call cannot stretch them. A raid whose end has come keeps its after card and CONTINUE.
	if (!S.bReplay && !S.bOver)
	{
		const double Now = FPlatformTime::Seconds();
		if (BrokenAt < 0.0 && TickFailures >= 3 && TickFailingSince >= 0.0 && Now - TickFailingSince > 2.0)
		{
			BrokenAt = Now;
			UE_LOG(LogTheater, Warning, TEXT("Air battle (live): TC.battleTick failed %d times in a row over %.1f s: the raid is stopped"),
				TickFailures, Now - TickFailingSince);
		}
		if (BrokenAt >= 0.0)
		{
			// (release 2, the scramble offer: an enemy raid he met himself goes back to his staff, who meet it as the month runs on)
			S.Note = S.bScramble ? "SOMETHING WENT WRONG AND THE BATTLE HAD TO STOP. YOUR STAFF MEETS THE RAID; BACK TO THE MAP IN A MOMENT"
				: "SOMETHING WENT WRONG AND THE RAID HAD TO STOP. NOTHING WAS LOST; BACK TO THE MAP IN A MOMENT";
			S.NoteAge = -1.0; // (held, and put back each frame: no other note takes its place)
			if (Now - BrokenAt > 4.0)
			{
				BrokenAt = -1.0;
				WayOut(TEXT("its rules failed mid-raid"));
				return; // (the scene is destroyed: nothing more of this frame is run)
			}
		}
	}
	if (Eye)
	{
		const FVector At = Eye->GetActorLocation() / UnitsPerMetre;
		S.Show.Eye = AirShow::Vec(At.Y, At.X, At.Z);
	}
	if (S.ShipGunsTurnOn == 1 && Stage)
	{
		// (whose light guns may turn as the last picture saw them: the show tells whom those follow while they do not fire)
		std::vector<int> May;
		Stage->GunsMayTurnOn(May);
		S.Show.SetGunLays(May);
	}
	{
		THEATER_SPEED_SCOPE(AirShow);
		TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_ShowAdvance);
		S.Show.Advance(LastFlown(Real, S.BattleT)); // (the row "flyLastShot": the battle over, they fly on home; off, S.BattleT)
	}
	RoughStep(); // (the row "flyRoughAir": what the gusts and this frame's bursts lay over each aircraft; off, nothing)
	StraightOn(); // (the row "flyStraightIn": what is flown out of sight, flown at once; off, nothing)
	TrailsFly(); // (the row "flyGrandTrails": where each trailing aircraft is now, AirBattleVapour.cpp; off, nothing)
	FirstWordStep(); // (the row "flyFirstOrders": his word in the opening film, carried out; off, nothing)
	NightStep(); // (a raid by night: its searchlights, flares and guns, AirBattleNight.cpp; by day, nothing)
	TipsFly(); // (the row "flyTipVapor": who pulls hard enough for vapor off his wingtips, AirBattleTips.cpp; off, nothing)
	if (!S.bFlyTried && !S.Show.Groups().empty())
	{
		// The flyover before the battle, once its first groups stand ("-TheaterNoFlyover" goes straight to the battle).
		S.bFlyTried = true;
		if (!FParse::Param(FCommandLine::Get(), TEXT("TheaterNoFlyover"))
			&& (S.Fly.Begin(S.Show.Groups(), S.Board.TargetX, S.Board.TargetY, S.Board.PlaceKind == "harbour")
				|| S.Fly.BeginHome(S.Show.Groups()))) // (an enemy raid he defends against, not in sight yet: what he defends, and his fighters going up)
		{
			// (a squadron that takes off from one of a stage's own runways runs along it: AIR-SCENE.md item 142)
			if (S.bHomeField && Stage && Stage->HasGround())
			{
				std::vector<AirDesk::Flyover::Strip> Strips;
				for (const FStageRunway& Runway : Stage->RunwaysOnBoard())
				{
					Strips.push_back({ Runway.At.X, Runway.At.Y, Runway.Heading, Runway.Long });
				}
				S.Fly.SetStrips(Strips);
			}
			// (the row "flyClimbShot", Brian's item 15: where no guard is up to show, the defence's squadron climbing toward
			// the raid, staged and drawn only in its shot: AirDesk::Flyover::BeginClimb and Climbers, Draw; off, as it was.
			// 23 December 2026, "why does the scramble fighters clip new show the fighters": where the defence still
			// waits on its fields, its first squadron off the grass, over the flight core's own ground)
			if (S.bClimbShot && S.Fly.BeginClimb(S.Board, S.Show.Groups(), S.Show.Ground))
			{
				UE_LOG(LogTheater, Display, TEXT("Air battle: the flyover's third shot, %s (\"The defence climbs in the opening\", flyClimbShot)."),
					S.Fly.Scrambling() ? TEXT("the defence's first squadron off its field") : TEXT("the defence climbing toward the raid"));
				HomeSun(); // (the row "flyHomeField": the sun let through the deck to that field; its ground and works: HomeStep)
			}
			// (the row "flyGrandOpen", Brian 25 December 2026: the raid's own shot is two, from beside one bomber out to all of
			// them, then from under them: Battle/AirGrand; off, or with fewer than three bombers up, as it was)
			if (FLandLive::RuleNow(TEXT("flyGrandOpen")) && S.Fly.BeginGrand(S.Show.Planes(), S.SkyPlace.Sun, S.Show.CloudTop))
			{
				UE_LOG(LogTheater, Display, TEXT("Air battle: the grand opening (\"Grand opening shots\", flyGrandOpen): %.1f s of the raid, from beside aircraft %d."), S.Fly.RaidEnds(), S.Fly.GrandStar());
			}
			S.bFlying = true;
			S.bFilmCut = false;
			S.FlyT = 0.0;
			S.FlyWaited = 0.0;
			S.FlyWide = 0.0;
			S.GlideT = -1.0;
			S.FlyBars = 1.0;
			UE_LOG(LogTheater, Display, TEXT("Air battle: the flyover, %.1f s: %s (group %d), the target, %s"), S.Fly.Length(),
				S.Fly.RaidUnseen() ? TEXT("no raid in sight yet") : TEXT("the raid"), S.Fly.RaidGroup(),
				S.Fly.GuardGroup() >= 0 ? TEXT("the guard") : TEXT("no guard up"));
		}
	}
	S.Desk.Reach(S.Show.Shown());
	// (release 2, row flyBombEye: the bomb run watched, read before the frame's effects are played and cleared; his
	// close view or the flyover while it is on gives it up, as AimEye returns before BombEyeAim in them; off, nothing)
	if (S.bBombEye)
	{
		if ((S.bClose || S.bFlying) && S.BombEye.Now().What != AirDesk::BombEye::Part::None)
		{
			S.BombEye.GiveUp();
		}
		if (S.bCityBurns)
		{
			std::vector<AirShow::Vec> Lit; // (the fires alight, for the eye that stays with them)
			for (size_t K = 0; K < S.CityLit && K < S.City.Fires().size(); ++K)
			{
				Lit.push_back(AirShow::Vec(S.City.Fires()[K].X, S.City.Fires()[K].Y, 0.0));
			}
			S.BombEye.Burning(Lit);
		}
		S.BombEye.SetDeck(S.Sky.Base, S.Sky.DeckTop);
		const bool bWatching = !S.BombEye.Over();
		S.BombEye.SetSun(AirShow::Vec(S.SkyPlace.Sun.X, S.SkyPlace.Sun.Y, S.SkyPlace.Sun.Z));
		S.BombEye.Watch(S.Show, S.Desk.MySideIndex());
		if (bWatching && S.BombEye.Over())
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: the bomb run's eye ends at air %.1f s: %.1f air s with the fall, %d bursts seen, %d fires alight."), S.Show.AirNow(),
				S.BombEye.FallFrom >= 0.0 ? S.Show.AirNow() - S.BombEye.FallFrom : 0.0, S.BombEye.BurstsSeen, static_cast<int32>(S.CityLit));
			UE_LOG(LogTheater, Display, TEXT("Air battle: the guns round the target have laid %d bursts, %d of them hanging at once at most."), S.Show.FlakFieldLaid(), S.Show.FlakFieldHung());
		}
	}
	PictureStands(Clocked > 0.0 ? Real : 0.0); // (release 2, row flyRoam: how long the picture has stood, for the films below; off, nothing)
	CityLook(Real, Clocked > 0.0); // (release 2, row flyCityBurns: the last look back at the city; off, nothing)
	ShipLook(Real, Clocked > 0.0); // (release 2, row flyShipFilm: the attacks on ships, and the torpedoes' tracks; off, nothing)
	CrashLook(Real, Clocked > 0.0); // (release 2, row flyCrashFilm: a collision, filmed; off, nothing)
	ClashLook(Real, Clocked > 0.0); // (release 2, row flyClashFilm: the first attack, filmed; off, nothing)
	BailLook(Real, Clocked > 0.0); // (release 2, row flyBailFilm: a crew that bails out, filmed; off, nothing)
	RoamLook(Real, Clocked > 0.0); // (release 2, row flyRoam: about the battle while his hands are off, after all of those; off, nothing)
	LastLook(Real); // (release 2, row flyLastShot: the battle over, those who are left on their way home; off, nothing)
	// (release 2, row flyCrewRadio: the crew radio steps on the show just advanced and on its effects, before they are
	// played and cleared; off, S.Radio is null and nothing here runs)
	if (S.Radio)
	{
		RadioTick(Real);
		if (ListenTill > ListenFrom && ListenFrom >= 0.0 && !ListenFolder.IsEmpty() && !bListenDone)
		{
			ListenTick();
		}
	}
	PlayEffects();
	S.Desk.Struck(S.Show.Marks(), S.Show.MarksCut()); // (release 2: a raid on troops' column as drawn struck, for its words; returns at once on any other raid)
	S.Desk.Landed(S.Show.Landed()); // (row flyShipStruck: the words keep to what the bombs have been seen to do; off, returns at once)
	S.Desk.Write(Real, S.Show.Groups(), S.ClockTag, S.Words);
	if (MetRealT < 0.0 && S.Desk.Head().Contact >= 0.0)
	{
		MetRealT = RealT;
	}
	// (1.5.1: every aircraft model of the raid made under the opening's black, once its first groups stand)
	if (S.bWarming && !bWarmShapes && !S.Show.Planes().empty())
	{
		WarmShapes();
	}
	// (the eye first: a cut to a new aircraft must draw it at its near shape on the very frame of the cut)
	AimEye(Real);
	TimeEyeAim(Real); // (development only, -TheaterAirTimeEye=box or =far: the Mac's timing run; nothing without the word)
	HomeStep(); // (the row "flyHomeField": the field under the opening's take-off, AirBattleHome.cpp)
	TownStep(); // (the row "flySharpTown": the target's quarter painted finer, AirBattleTown.cpp)
	TrailsBuild(); // (the row "flyGrandTrails": the trails' ribbons for this eye, begun on a worker; off, nothing)
	NightBuild(); // (a raid by night: the stars, the lamps, and the lights' shapes for this eye, begun on a worker; by day, nothing)
	Draw(Real);
	// The effects kits' own frames in two halves (the production lead's FX2, the kit's TickBegin and TickEnd): each
	// kit's Draw on a worker while the sky is painted, begun once the frame's shells, fires and trails are given and the
	// eye is set, ended once the sky is done. What is asked of a kit between (the sky behind the smoke, WeatherAt) is
	// held and done at TickEnd, first seen the next frame, as after a Tick. "-TheaterFxOneTick": both on this thread
	// after the sky, as before.
	static const bool bFxOneTick = FParse::Param(FCommandLine::Get(), TEXT("TheaterFxOneTick"));
	const bool bFxHalves = Effects && Eye && !bFxOneTick;
	int32 ViewW = 1600;
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D Size;
		GEngine->GameViewport->GetViewportSize(Size);
		ViewW = FMath::Max(1, static_cast<int32>(Size.X));
	}
	const FLinearColor Hour = NightSmoke(); // (what the hour does to smoke: white by day)
	FBattleJolt Jolt;
	if (bFxHalves)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_EffectsBegin);
		Jolt = Effects->TickBegin(S.Show.AirNow(), Eye->GetActorLocation(), Eye->GetActorRotation(), Eye->GetCameraComponent()->FieldOfView, ViewW, Hour);
		if (GroundFx)
		{
			const FBattleJolt Under = GroundFx->TickBegin(S.Show.AirNow(), Eye->GetActorLocation(), Eye->GetActorRotation(), Eye->GetCameraComponent()->FieldOfView, ViewW, Hour);
			Jolt.Offset += Under.Offset;
			Jolt.RollDegrees += Under.RollDegrees;
		}
	}
	DrawSky();
	if (Eye)
	{
		ZenithAt(Eye->GetActorLocation());
		HazeBandAt(Eye->GetActorLocation());
		WeatherAt(Eye->GetActorLocation());
		DeckSheetAt(Eye->GetActorLocation());
	}
	if (Effects && Eye)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_EffectsTick);
		if (bFxHalves)
		{
			Effects->TickEnd();
			if (GroundFx)
			{
				GroundFx->TickEnd();
			}
		}
		else
		{
			Jolt = Effects->Tick(S.Show.AirNow(), Eye->GetActorLocation(), Eye->GetActorRotation(), Eye->GetCameraComponent()->FieldOfView, ViewW, Hour);
			if (GroundFx)
			{
				const FBattleJolt Under = GroundFx->Tick(S.Show.AirNow(), Eye->GetActorLocation(), Eye->GetActorRotation(), Eye->GetCameraComponent()->FieldOfView, ViewW, Hour);
				Jolt.Offset += Under.Offset;
				Jolt.RollDegrees += Under.RollDegrees;
			}
		}
		if (S.bClose)
		{
			// (the braced camera's jolt, in the close view only: the overview stays still)
			Eye->SetActorLocationAndRotation(Eye->GetActorLocation() + Jolt.Offset, Eye->GetActorRotation() + FRotator(0.0, 0.0, Jolt.RollDegrees));
		}
	}
	SkyLeanStep(); // (tc.Speed.AirSkyOnce, tc.Speed.AirSkyTrim: once the eye is aimed and jolted; both 0, nothing)
	TrailsShow(); // (and sent, in the frame that began them)
	NightShow();
	// film critic: the camera as drawn this frame (its jolt on), its shot and the aircraft in frame
	if (FilmCritic::On() && Eye) { FilmCritic::Air(this, S, *Eye, UnitsPerMetre, DeltaSeconds, ShipsLook >= 0 ? TEXT("overview-ships") : GunsLook >= 0 ? TEXT("overview-guns") : bChutesLook ? TEXT("overview-chutes") : TEXT("overview")); }
	if (Stage)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_StageAdvance);
		THEATER_SPEED_SCOPE(AirStage);
		Stage->LightWakes(WeatherSun, WeatherSky);
		Stage->SeaLitBy(BattleKey.Get());
		if (S.ShipSideGunsOn == 1)
		{
			Stage->TrainOnPlanes(S.Show.AirNow());
		}
		CrewsToStations();
		Stage->Advance(S.Show.AirNow());
		// (row "flyShipGunsOut": a main turret that a bomb has struck smokes, its guns down on their stops)
		for (const TPair<int32, int32>& Hit : Stage->TakeTurretsStruck())
		{
			TArray<FStageTurret> Has;
			if (Stage->Turrets(Hit.Key, Has) && Has.IsValidIndex(Hit.Value) && !Stage->IsGunOut(Hit.Key, Has[Hit.Value].Mount))
			{
				const FStageTurret& Is = Has[Hit.Value];
				Stage->GunOut(Hit.Key, Is.Mount, TEXT("burst"), S.Show.AirNow());
				Stage->TrainGun(Hit.Key, Is.Mount, Is.Rest + (Hit.Key % 2 ? 4.0 : -4.0), Is.LiftLeast, 0.0);
			}
		}
	}
	// (flyDeckCrew: men who jumped off a ship going down go into the sea with a splash, a filmed column like a shell's, as high
	// as a man; Battle/DECK-CREW.md)
	if (Stage && S.bFilmWater)
	{
		TArray<FVector> WentIn;
		Stage->TakeCrewSplashes(WentIn);
		if (FBattleEffects* Kit = WentIn.Num() > 0 ? GroundKit() : nullptr)
		{
			for (const FVector& At : WentIn)
			{
				Kit->ShellOfSize(At, TEXT("man_over"), TEXT("water"));
			}
		}
	}
	Play(Real);
	PlaceTags();
	ReadMoments();
	if (S.NoteAge >= 0.0 && !S.Note.empty())
	{
		S.NoteAge += Real;
		if (S.NoteAge > 4.0)
		{
			S.Note.clear();
		}
	}
	// The battle's end: the over line shown, then the after card a few seconds on.
	if (S.Desk.Head().bOver && S.Show.Shown() >= S.Desk.Head().T - 1e-6)
	{
		if (!S.bOver)
		{
			S.bOver = true;
			S.OverRealT = 0.0;
			if (S.bReplay)
			{
				S.Desk.SettleFrom(S.Recording.Card); // (a set piece's end as its recorded card books it, as a live raid's)
			}
			if (!S.bReplay && Session)
			{
				FString Reply, Error;
				AirFeed::Json Ended;
				std::string Why;
				AirFeed::After After;
				// (release 1.5: an answer of null is the rules saying the battle is not over: nothing to book, as a failure;
				// "-TheaterAirRulesFailEnd" fails it on purpose, for the Mac's check of the card that says so)
				const bool bFailEnd = FParse::Param(FCommandLine::Get(), TEXT("TheaterAirRulesFailEnd"));
				if (bFailEnd)
				{
					Error = TEXT("failed on purpose (-TheaterAirRulesFailEnd)");
				}
				const bool bEnded = !bFailEnd && Session->CallBattle(TEXT("battleEnd"), TEXT("[]"), Reply, Error) && !Reply.TrimStartAndEnd().Equals(TEXT("null"));
				if (bEnded)
				{
					EndReply = Reply; // (release 1.6: for HandBack at CONTINUE, the raid booked as the rules answered it)
				}
				else
				{
					UE_LOG(LogTheater, Warning, TEXT("Air battle: TC.battleEnd failed: %s"), Error.IsEmpty() ? TEXT("it answered null") : *Error);
				}
				if (bEnded && AirFeed::Parse(AirParts::Narrow(Reply), Ended, Why) && AirFeed::ReadAfter(Ended["after"], After))
				{
					S.Card = S.Desk.CardOf(After);
					TipFor();
					// (release 1.5, the playtester's finding 2: the bar and the music end on the side the card books, not on
					// the view's stamp, which a raid handed to the staff or an unopposed sky fight can contradict)
					S.Desk.SettleFrom(After);
					if (S.Desk.Winner() != S.Desk.Head().Winner)
					{
						UE_LOG(LogTheater, Display, TEXT("Air battle: the after card (%s) books the other side from the view's stamp (%s): the bar and the music follow the card"),
							*AirParts::Wide(After.Level), *AirParts::Wide(S.Desk.Head().Winner.empty() ? std::string("none") : S.Desk.Head().Winner));
					}
				}
				else
				{
					// (release 1.5: an end the rules failed, or answered with no card the scene can read: the after card all
					// the same, saying so, with CONTINUE on it as ever; handed back, a failed end books nothing)
					S.Card = AirDesk::Card();
					S.Card.Kicker = "THE RAID";
					S.Card.Level = bEnded ? "OVER" : "NOT BOOKED";
					S.Card.Title = bEnded ? "The raid is over" : "The raid's end could not be booked";
					S.Card.Lines.push_back(bEnded ? "What came of it is on the map." : "Its rules failed at its end, so nothing is booked.");
					if (!bEnded)
					{
						// (release 2, the scramble offer: handed back empty, the campaign leaves the raid to his staff, TC.scrambleLeave)
						S.Card.Lines.push_back(S.bScramble ? "Your staff meets the raid, and the month goes on." : "FLY THE RAID on its card still sends your crews.");
					}
				}
			}
		}
		S.OverRealT += Real;
		if (S.OverRealT > 4.0)
		{
			S.bCard = true;
		}
	}
	TakeShots(Real);
	if (Stage && Eye)
	{
		// (tc.Speed.PlainSea: which of the sea lies too far off for a whitecap, for the eye as this picture has it)
		FVector2D Window = FVector2D::ZeroVector;
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->GetViewportSize(Window);
		}
		Stage->SeaSeenFrom(Eye->GetActorLocation(), Eye->GetCameraComponent()->FieldOfView, Window.X > 0.0 && Window.Y > 0.0 ? Window.X / Window.Y : 1.6);
	}
}

void AAirBattle::Feed()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_Feed);
	THEATER_SPEED_SCOPE(AirFeed);
	FAirBattleState& S = *State;
	auto Take = [this, &S](const AirFeed::Frame& View)
	{
		S.Show.Take(View.Head.T, View.Groups, View.Events, View.Ships, &View.Marks); // (release 2: a raid on troops' view.marks; none elsewhere)
		if (S.Radio)
		{
			S.Radio->Take(View.Events); // (release 2, the crew radio: each loss's chutes and its way down)
		}
		for (const AirShow::Ship& Ship : View.Ships)
		{
			GunNations.Add(ShipGuns::OwnerOf(Ship.Id), AirParts::KitNation(Ship.Nation));
			NoteShip(ShipNames, CapitalShips, Ship);
		}
		S.Desk.Take(View);
		S.FedT = View.Head.T;
	};
	if (S.bReplay)
	{
		while (S.NextView < S.Recording.Views.size() && S.Recording.Views[S.NextView].Head.T <= S.BattleT + 1.0 + 1e-9)
		{
			Take(S.Recording.Views[S.NextView++]);
		}
		return;
	}
	// Live: the rules run a battle second ahead of what is shown, so the flight core always has the next view in hand.
	if (!Session || S.Desk.Head().bOver)
	{
		return;
	}
	const double Owed = S.BattleT + 1.0 - S.FedT;
	if (Owed <= 1e-6)
	{
		return;
	}
	// (release 1.5: a tick the rules fail, or answer with no view the scene can read, is counted; a run of them is the
	// raid's way out, in Tick. Logged at the first and every 60th, not every frame.)
	auto Failed = [this](const FString& What)
	{
		if (TickFailures++ == 0)
		{
			TickFailingSince = FPlatformTime::Seconds();
		}
		if (TickFailures == 1 || TickFailures % 60 == 0)
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: TC.battleTick failed (%d in a row): %s"), TickFailures, *What);
		}
	};
	// (release 1.5, for the Mac's check of the way out: "-TheaterAirRulesFailAt=40" fails every tick from battle second 40)
	static const double FailAt = []
	{
		double At = -1.0;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterAirRulesFailAt="), At);
		return At;
	}();
	if (FailAt >= 0.0 && S.FedT >= FailAt)
	{
		Failed(TEXT("failed on purpose (-TheaterAirRulesFailAt)"));
		return;
	}
	FString Reply, Error;
	if (!Session->CallBattle(TEXT("battleTick"), FString::Printf(TEXT("[%.4f]"), Owed), Reply, Error))
	{
		Failed(Error);
		return;
	}
	AirFeed::Json Ticked;
	std::string Why;
	AirFeed::Frame View;
	if (!AirFeed::Parse(AirParts::Narrow(Reply), Ticked, Why) || !AirFeed::ReadView(Ticked, S.Board, View))
	{
		Failed(TEXT("its view could not be read ") + AirParts::Wide(Why));
		return;
	}
	TickFailures = 0;
	TickFailingSince = -1.0;
	if (View.Head.T > S.FedT + 1e-9)
	{
		Take(View);
	}
}

void AAirBattle::B17FineRead()
{
	// The Battle rules card's "Finer B-17" (FLandLive's rule "b17Fine", release 2; off until the Mac has timed it and the
	// art director has passed it): read once, as the battle begins and before any of its shapes is made, so that every
	// reader of the B-17's file, every shape kept for the run, the flight core's engines (AirShow::ShapeOf) and the
	// nose-art panels agree for the whole battle. Said only when on: off, the battle's log is as it was before.
	if (!State)
	{
		return;
	}
	AirShow::SetNewB17(false); // (the row "flyB17New": read at the end, B17NewRead; until then her file is the finer one's)
	State->B17FineOn = FLandLive::RuleNow(TEXT("b17Fine")) ? 1 : 0;
	if (State->B17FineOn == 1 && !FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Models") / (AirParts::Wide(AirShow::FileOf("B17", true)) + TEXT(".json"))))
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: finer B-17: Content/Models/B17Fine.json is not in the build, so the older B-17 flies."));
		State->B17FineOn = 0;
	}
	AirShow::SetFineB17(State->B17FineOn == 1);
	bB17FineHeldSaid = false;
	bNearRoomSaid = false;
	NearKeys.clear();
	if (State->B17FineOn == 1)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: finer B-17: on (the Battle rules card's Finer B-17, or -TheaterAirB17Fine); at most %d of her close-up shapes made in a battle, or with the row flyB17New drawn at once (-TheaterAirB17FineNear=N)."),
			B17FineNearMost());
	}
	B17NewRead(); // (the row "flyB17New", which takes the finer one's place: AirBattleHull.inl)
	PlaneSkinsRead(); // (and painted sheets for any other aircraft that has them: AirBattleSkins.inl)
	FarPaintRead(); // (the row "flyFarPaint", for both past 300 m: AirBattleFar.inl)
	WreckRead(); // (the row "flyRealWreck": AirBattleWreck.inl)
}

void AAirBattle::B17SheenRead()
{
	// The Battle rules card's "B-17 paint sheen" (FLandLive's rule "flyB17Sheen", AIR-SCENE.md item 101; with the Finer
	// B-17): her paint's own finish a point, Content/Data/AirSkin/B17Fine-sheen.json (pass 2's Tools/make_air_skin.py
	// --sheen-out; Battle/AirSheen), and her model file's own baked corner shade (B17Fine.json's "shade", the row
	// flyPlaneShade's), read here once a run as the battle begins, before any shape is made, and kept with the launch
	// word's numbers. With the row off nothing is read, nothing is said, no shape's key changes and every aircraft keeps
	// the inks it had.
	static AirSheen::Sheen SheenKept;
	static bool bSheenKeptRead = false;
	SheenNow = nullptr; // (an earlier battle's sheen never lingers)
	SheenInk = nullptr;
	SheenCopyInk = nullptr;
	if (!State)
	{
		return;
	}
	State->B17SheenOn = 0;
	if (!FLandLive::RuleNow(TEXT("flyB17Sheen")))
	{
		return;
	}
	if (State->B17FineOn != 1)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: B-17 paint sheen: on, but the Finer B-17 is off, so no B-17 wears it (it is her file's finish)."));
		return;
	}
	if (State->B17NewOn == 1)
	{
		return; // (the row "flyB17New": her finish is on her painted sheets)
	}
	if (!bSheenKeptRead)
	{
		// (her file's points: the sheen file is one a point of them, and so is her baked shade)
		constexpr size_t NearPoints = 148192, FarPoints = 15534;
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("Data/AirSkin/B17Fine-sheen.json"))))
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: B-17 paint sheen: Content/Data/AirSkin/B17Fine-sheen.json could not be read, so her paint stays matt."));
			return;
		}
		std::string Why;
		if (!AirSheen::Read(std::string(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num())), NearPoints, FarPoints, SheenKept, Why))
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: B-17 paint sheen: Content/Data/AirSkin/B17Fine-sheen.json does not read (%s), so her paint stays matt."), UTF8_TO_TCHAR(Why.c_str()));
			return;
		}
		// (her corner shade, so that a nook's sheen is shallower: only with the row flyPlaneShade on, which lays the
		// same shade on her colour; a file without it, or that row off, keeps every corner's whole light)
		SheenKept.NearShade.clear();
		SheenKept.FarShade.clear();
		TArray<uint8> ModelBytes;
		if (FFileHelper::LoadFileToArray(ModelBytes, *(FPaths::ProjectContentDir() / TEXT("Models") / (AirParts::Wide(AirShow::FileOf("B17", true)) + TEXT(".json")))))
		{
			std::string ShadeWhy;
			if (!AirSheen::ReadShade(std::string(reinterpret_cast<const char*>(ModelBytes.GetData()), static_cast<size_t>(ModelBytes.Num())), NearPoints, FarPoints, SheenKept.NearShade, SheenKept.FarShade, ShadeWhy))
			{
				SheenKept.NearShade.clear();
				SheenKept.FarShade.clear();
				UE_LOG(LogTheater, Display, TEXT("Air battle: B-17 paint sheen: her file's corner shade does not read (%s): her sheen is laid as deep in her corners as in the open."), UTF8_TO_TCHAR(ShadeWhy.c_str()));
			}
		}
		// (the material's numbers, for stills without a rebuild: -TheaterAirB17SheenInk=gain,floor,spec,metal,glare,graze,
		// metalfrom, each optional; read once with the file, so the kept sheen is never written again once a shape holds it)
		FString Asked;
		if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirB17SheenInk="), Asked, false))
		{
			if (!AirSheen::ParseTune(std::string(TCHAR_TO_UTF8(*Asked)), SheenKept.Look, Why))
			{
				UE_LOG(LogTheater, Warning, TEXT("Air battle: B-17 paint sheen: -TheaterAirB17SheenInk=%s: %s."), *Asked, UTF8_TO_TCHAR(Why.c_str()));
			}
		}
		bSheenKeptRead = true;
	}
	SheenNow = &SheenKept;
	State->B17SheenOn = 1;
}

void AAirBattle::MustangMetalRead()
{
	// The Battle rules card's "Silver Mustang" (FLandLive's rule "flyMustangMetal", AIR-SCENE.md item 101). Brian, 27
	// November: "shouldnt the p-51 mustangs be silver with black paint?", then "it should be shiny silver", "metalic".
	// Her file, Content/Models/MustangBare.json (Tools/mustang_bare.py from the air rules thread's issue-13 file, the art
	// director's pick: E0E3E5 at roughness 0.28; her corner shade baked by Tools/plane_shade.py as every aircraft's),
	// is kept beside Mustang.json so that the row off draws every Mustang as before. Read once a run and kept. From
	// when she flies bare: her own file's "natural metal, black bands" scheme (the historian's April 1944); with the
	// campaign's one look on, every month (unit-table.json's one_look: Brian named her coat himself).
	static AirSheen::OwnFinish BareKept;
	static int32 BareFromKept = -1;
	static bool bBareKeptRead = false;
	BareNow = nullptr; // (an earlier battle's never lingers)
	BareInk = nullptr;
	BareCopyInk = nullptr;
	if (!State)
	{
		return;
	}
	State->MustangMetalOn = 0;
	if (!FLandLive::RuleNow(TEXT("flyMustangMetal")))
	{
		return;
	}
	if (!bBareKeptRead)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("Models/MustangBare.json"))))
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: silver Mustang: Content/Models/MustangBare.json could not be read, so every Mustang flies as before."));
			return;
		}
		std::string Why;
		if (!AirSheen::ReadOwn(std::string(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num())), BareKept, Why))
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: silver Mustang: Content/Models/MustangBare.json does not read (%s), so every Mustang flies as before."), UTF8_TO_TCHAR(Why.c_str()));
			return;
		}
		TArray<uint8> DatedBytes;
		if (FFileHelper::LoadFileToArray(DatedBytes, *(FPaths::ProjectContentDir() / TEXT("Models/Mustang.json"))))
		{
			BareFromKept = AirSheen::BareFromMonth(std::string(reinterpret_cast<const char*>(DatedBytes.GetData()), static_cast<size_t>(DatedBytes.Num())));
		}
		// (the material's numbers, for stills without a rebuild: -TheaterAirMustangMetalInk=gain,floor,spec,metal,glare,
		// graze,metalfrom, each optional, over her own (a floor of 0.25, no glare guard); 0.32 is the art director's
		// fall-back floor if the Mac shows sparkle)
		FString Asked;
		if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirMustangMetalInk="), Asked, false))
		{
			if (!AirSheen::ParseTune(std::string(TCHAR_TO_UTF8(*Asked)), BareKept.Look, Why))
			{
				UE_LOG(LogTheater, Warning, TEXT("Air battle: silver Mustang: -TheaterAirMustangMetalInk=%s: %s."), *Asked, UTF8_TO_TCHAR(Why.c_str()));
			}
		}
		bBareKeptRead = true;
	}
	BareFromMonth = BareFromKept;
	BareNow = &BareKept;
	State->MustangMetalOn = 1;
}

// The timing eye's word, read once: 0 none, 1 "box", 2 "far", 3 "both" (TimeEyeAim; and RealPaceRead, for the timing
// eye's run keeps x1 at real time).
static int32 TimeEyeAsked()
{
	static const int32 Asked = []()
	{
		FString Word;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterAirTimeEye="), Word);
		return Word.Equals(TEXT("box"), ESearchCase::IgnoreCase) ? 1 : Word.Equals(TEXT("far"), ESearchCase::IgnoreCase) ? 2 : Word.Equals(TEXT("both"), ESearchCase::IgnoreCase) ? 3 : 0;
	}();
	return Asked;
}

// Development only, "-TheaterAirRideType=SBD": every ride the view picks for itself is taken on that aircraft type (the
// name the battle's recording gives it) while one of it can be ridden, so that a picture run can be made to look at one
// type close up. Nothing without the word, and nothing while none of the type is among those offered.
static void RideTypeOnly(std::vector<AirShow::PlaneOut>& Offered)
{
	static const FString Asked = []()
	{
		FString Word;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterAirRideType="), Word);
		return Word;
	}();
	if (Asked.IsEmpty())
	{
		return;
	}
	std::vector<AirShow::PlaneOut> Only;
	for (const AirShow::PlaneOut& P : Offered)
	{
		if (Asked.Equals(AirParts::Wide(P.Model), ESearchCase::IgnoreCase))
		{
			Only.push_back(P);
		}
	}
	if (!Only.empty())
	{
		Offered = Only;
	}
}

void AAirBattle::RealPaceRead()
{
	// The Battle rules card's "Raids fly at the slower, real pace" (FLandLive's rule "airRealPace", AIR-SCENE.md item 84;
	// Brian, 27 November 2026 01:19:44Z: "the bombers look like they are going to fast past the clouds", and 01:19:53Z:
	// "lets try making the 1/2 speed the normal speed of their flight"). Read once, as the battle begins, into its clock:
	// on, the x1 he sees runs what x1/2 ran (half of real time) and every button scales from it; the x10 of the run-up
	// and the run home stays the battle's own. Not for a picture run, the timing eye or a run of fixed steps: their
	// pictures, holds and marks are timed at today's x1, so they keep it. Said only when on: off, the log is as it was.
	if (!State)
	{
		return;
	}
	const bool bRow = FLandLive::RuleNow(TEXT("airRealPace"));
	// (a run of fixed steps: the engine steps fixed when it is benchmarking (-benchmark) or told to (-UseFixedTimeStep,
	// -Deterministic), two flags; -fps=N alone only sets the step's length)
	const bool bTimed = !ShotFolder.IsEmpty() || TimeEyeAsked() != 0 || FApp::IsBenchmarking() || FApp::UseFixedTimeStep();
	State->Clock.SetRealPace(bRow && !bTimed);
	if (bRow)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the slower pace: %s"), bTimed
			? TEXT("on, but this is a picture run, the timing eye or a run of fixed steps: x1 stays real time")
			: TEXT("on (the Battle rules card's Raids fly at the slower, real pace, or -TheaterAirRealPace): x1 runs at half of real time, as x1/2 ran"));
	}
	// The Battle rules card's "Long flights are cut, not fast-forwarded" (rule "flyTimeCut", AIR-SCENE.md item 116; Brian,
	// 22 December 2026 17:08Z: "the bombers are still flying to fast past the clouds. i thought we fixed this"): the
	// clock's own x10, until the formations meet and on the way home, flown behind a black (AirDesk::TimeCut, Tick). Read
	// here, once, with the pace. Not for a run that is timed (as above) or that nobody watches (-unattended: the Mac's
	// jobs take their pictures and marks by the clock's own run), unless -TheaterAirTimeCut asks for it by name.
	const bool bCutRow = FLandLive::RuleNow(TEXT("flyTimeCut"));
	const bool bCutAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterAirTimeCut"));
	State->bTimeCut = bCutRow && (bCutAsked || !(bTimed || FApp::IsUnattended()));
	if (bCutRow)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: long flights cut: %s"), State->bTimeCut
			? TEXT("on (the Battle rules card's Long flights are cut, not fast-forwarded, or -TheaterAirTimeCut): the clock's x10 is flown behind a black")
			: TEXT("on, but this run is timed or unattended: the clock's x10 runs in view (-TheaterAirTimeCut for the cut)"));
	}
	// The Battle rules card's "Straight into the fight" (rule "flyStraightIn"; Brian, 25 December 2026 03:47Z: "i dont like
	// the minute later count down before the battle", "it is just a waste of time"): the same cut with no title, no words
	// and no count, from the opening film's last frame to the formations meeting, and as long as the reckoning takes
	// (AirDesk::TimeCut::SetStraight; FilmCuts, FilmStep and StraightOn in AirBattleHud.cpp). Only where the cut is on.
	State->bNextMoment = NextMomentOn();
	State->bStraightIn = State->bTimeCut && FLandLive::RuleNow(TEXT("flyStraightIn"));
	State->Cut.SetStraight(State->bStraightIn);
	if (State->bStraightIn)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: straight into the fight: on: the long flights are cut to a blink, with no words"));
	}
	// The Battle rules card's "Orders before the formations meet" (rule "flyFirstOrders"; Brian, 24 December 2026 12:37Z):
	// read with the two above and kept from the same runs, unless -TheaterAirFirstOrders asks for it by name; only a battle
	// he fights himself, on the plainer screen (flyClearHud), whose keys and buttons it shares.
	const bool bFirstRow = FLandLive::RuleNow(TEXT("flyFirstOrders"));
	State->bFirstOrders = bFirstRow && ClearHudOn() && (FParse::Param(FCommandLine::Get(), TEXT("TheaterAirFirstOrders")) || !(bTimed || FApp::IsUnattended()));
	if (bFirstRow)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: orders before the formations meet: %s"), State->bFirstOrders
			? TEXT("on: the opening film asks whether his fighters climb above the enemy first")
			: TEXT("on, but not with the old screen, nor in a run that is timed or unattended (-TheaterAirFirstOrders asks for it by name)"));
	}
	// The Battle rules card's "Say what an order does" (rule "flyOrderWords", 25 December 2026): the plainer screen's.
	State->bOrderWords = FLandLive::RuleNow(TEXT("flyOrderWords")) && ClearHudOn();
}

int32 AAirBattle::B17FineNearMost()
{
	if (AirShow::NewB17())
	{
		return HullNearMost(); // (the row "flyB17New": they share her meshes)
	}
	// (each finer B-17 that once comes near keeps her close-up shape for the battle, some 31 to 37 MB a copy by arithmetic:
	// no more than this many are made for bombers not ridden; each bomber ridden (the close view's, the timing eye's) gets
	// hers as well and keeps it, so a battle holds at most this many plus the bombers ridden in it; the rest stay on her
	// far shape however near they come)
	static const int32 Most = []()
	{
		int32 Asked = 8;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterAirB17FineNear="), Asked);
		return FMath::Clamp(Asked, 0, 1000);
	}();
	return Most;
}

bool AAirBattle::B17FineNearRoom(const FPlaneMade& Made, int32 Key)
{
	// (those that share their type's meshes: the nearest of them, NearRoomFor; the counts below are of near shapes made and kept)
	if ((Made.bFine || Made.bPlanesFine) && NearShared(Made))
	{
		return std::binary_search(NearKeys.begin(), NearKeys.end(), Key);
	}
	// (the finer bombers and attack aircraft, row flyPlanesFine: counted apart, PlanesFineNearRoom)
	if (Made.bPlanesFine && !Made.bNearMade)
	{
		return PlanesFineNearRoom(Made);
	}
	if (!Made.bFine || Made.bNearMade)
	{
		return true;
	}
	int32 Kept = 0;
	for (const TPair<int32, FPlaneMade>& Each : PlaneMade)
	{
		Kept += Each.Value.bFine && Each.Value.bNearMade ? 1 : 0;
	}
	if (Kept < B17FineNearMost())
	{
		return true;
	}
	if (!bB17FineHeldSaid)
	{
		bB17FineHeldSaid = true;
		UE_LOG(LogTheater, Display, TEXT("Air battle: finer B-17: %d close-up shapes made, the most a battle keeps (-TheaterAirB17FineNear=N): any other B-17 that comes near stays on her far shape."), Kept);
	}
	return false;
}

namespace
{
	/** The row "flyPropOverCloud"'s law as the battle read it (AAirBattle::PropCloudOn; Battle/AirLooks.h). */
	AirLooks::CloudLaw CloudLawOf(const FAirBattleState& CloudState)
	{
		AirLooks::CloudLaw Law;
		Law.Gain = CloudState.PropCloudGain;
		Law.Most = CloudState.PropCloudMost;
		Law.TipGain = CloudState.PropCloudTipGain;
		Law.Floor = static_cast<unsigned char>(FMath::Clamp(FMath::RoundToInt(CloudState.PropCloudFloor), 0, 255));
		return Law;
	}
}

void AAirBattle::PlanesFineRead()
{
	// The Battle rules card's "Finer bombers and attack aircraft" (FLandLive's rule "flyPlanesFine", AIR-SCENE.md item 100):
	// the He 111, the Stuka, the Sturmovik and the plain twin-engined bomber drawn from the modeller's newer files
	// (He111Fine.json, StukaFine.json, SturmovikFine.json, BomberFine.json; and the Lancaster, item 107, from
	// LancasterFine.json; and the Dauntless, the Kate and the Val, item 117, from DauntlessFine.json, KateFine.json and
	// ValFine.json), read once as the battle begins, as the finer
	// B-17 is (B17FineRead): every reader of their files, every shape kept for the run and the flight core's engines
	// (AirShow::SetFinePlanes) agree for the whole battle. Off when any of the eight is not in the build. Said only when on.
	if (!State)
	{
		return;
	}
	State->PlanesFineOn = FLandLive::RuleNow(TEXT("flyPlanesFine")) ? 1 : 0;
	if (State->PlanesFineOn == 1)
	{
		static const TCHAR* const FineFiles[] = { TEXT("He111Fine"), TEXT("StukaFine"), TEXT("SturmovikFine"), TEXT("BomberFine"), TEXT("LancasterFine"),
			TEXT("DauntlessFine"), TEXT("KateFine"), TEXT("ValFine") };
		for (const TCHAR* FineFile : FineFiles)
		{
			if (!FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Models") / (FString(FineFile) + TEXT(".json"))))
			{
				UE_LOG(LogTheater, Warning, TEXT("Air battle: finer bombers and attack aircraft: Content/Models/%s.json is not in the build, so the older eight fly."), FineFile);
				State->PlanesFineOn = 0;
				break;
			}
		}
	}
	AirShow::SetFinePlanes(State->PlanesFineOn == 1);
	bPlanesFineHeldSaid = false;
	if (State->PlanesFineOn == 1)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: finer bombers and attack aircraft: on (the Battle rules card's Finer bombers and attack aircraft, or -TheaterAirPlanesFine); at most %d of their close-up shapes made in a battle (-TheaterAirPlanesFineNear=N)."),
			PlanesFineNearMost());
	}
}

int32 AAirBattle::PlanesFineNearMost()
{
	// (as B17FineNearMost: each finer He 111, Stuka, Sturmovik, plain bomber, Lancaster, Dauntless, Kate or Val that once comes near keeps her
	// close-up shape for the battle, 44,000 to 79,000 triangles, about half a finer B-17's; no more than this many, the eight
	// together, for aircraft not ridden; the rest stay on their far shapes however near they come)
	static const int32 Most = []()
	{
		int32 Asked = 8;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterAirPlanesFineNear="), Asked);
		return FMath::Clamp(Asked, 0, 1000);
	}();
	return Most;
}

bool AAirBattle::PlanesFineNearRoom(const FPlaneMade& Made)
{
	if (!Made.bPlanesFine || Made.bNearMade)
	{
		return true;
	}
	int32 Kept = 0;
	for (const TPair<int32, FPlaneMade>& Each : PlaneMade)
	{
		Kept += Each.Value.bPlanesFine && Each.Value.bNearMade ? 1 : 0;
	}
	if (Kept < PlanesFineNearMost()) // (painted ones share their type's meshes: NearRoomFor's)
	{
		return true;
	}
	if (!bPlanesFineHeldSaid)
	{
		bPlanesFineHeldSaid = true;
		UE_LOG(LogTheater, Display, TEXT("Air battle: finer bombers and attack aircraft: %d close-up shapes made, the most a battle keeps (-TheaterAirPlanesFineNear=N): any other that comes near stays on her far shape."), Kept);
	}
	return false;
}

bool AAirBattle::PropSpinOn()
{
	// The Battle rules card's "Turning airscrews" (FLandLive's rule "flyPropSpin", release 2; off until the Mac has
	// timed it and the art director has passed it): read once a battle, as its first shape is asked for (ShapeFor), so
	// that every shape it makes follows it. Without the airscrews' own ink (M_Highlight, DiscInk) no screw is found, and
	// the row stays off. Said only when on: off, the battle's log is as it was before.
	if (!State)
	{
		return false;
	}
	if (State->PropSpinOn < 0)
	{
		State->PropSpinOn = DiscInk && FLandLive::RuleNow(TEXT("flyPropSpin")) ? 1 : 0;
		if (State->PropSpinOn == 1)
		{
			if (!ScrewHaze)
			{
				// (M_Highlight's look made usable on the copies, Tools/build_content.py's M_ScrewHaze: M_Highlight itself is
				// not, and on a copy the engine would draw the default material in its place)
				if (UMaterialInterface* Haze = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_ScrewHaze.M_ScrewHaze"), nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					ScrewHaze = UMaterialInstanceDynamic::Create(Haze, this);
					ScrewHaze->SetScalarParameterValue(TEXT("Brightness"), 1.0f);
				}
			}
			if (ScrewHaze)
			{
				UE_LOG(LogTheater, Display, TEXT("Air battle: turning airscrews: on (the Battle rules card's Turning airscrews, or -TheaterAirPropSpin): no still blades past 300 m, each airscrew an even haze there (M_ScrewHaze), a stronger smear close to."));
			}
			else
			{
				UE_LOG(LogTheater, Warning, TEXT("Air battle: turning airscrews: on, but /Game/Campaign/Materials/M_ScrewHaze is missing (run Tools/build_content.sh): past 300 m the blades stay standing as before (no haze to put in their place); close to, the stronger smear."));
			}
		}
	}
	return State->PropSpinOn == 1;
}

bool AAirBattle::PropSoftOn()
{
	if (!State)
	{
		return false;
	}
	if (State->PropSoftOn < 0)
	{
		State->PropSoftOn = DiscInk && FLandLive::RuleNow(TEXT("flyPropSoft")) ? 1 : 0;
		if (State->PropSoftOn == 1)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: airscrews a soft blur close to: on (the Battle rules card's row flyPropSoft, or -TheaterAirPropSoft): close to, each airscrew a see-through grey blur with faint blade arcs (never over %.2f); no modeller's blur disc drawn solid, near or far."),
				AirLooks::SoftMost);
		}
	}
	return State->PropSoftOn == 1;
}

bool AAirBattle::PropFilmOn()
{
	if (!State)
	{
		return false;
	}
	if (State->PropFilmOn < 0)
	{
		State->PropFilmOn = DiscInk && FLandLive::RuleNow(TEXT("flyPropFilm")) ? 1 : 0;
		if (State->PropFilmOn == 1)
		{
			// (development only: -TheaterAirPropFilmStrength=1.4 draws the veil 1.4 times as dark, for the Mac's eye)
			float FilmStrength = 1.0f;
			FParse::Value(FCommandLine::Get(), TEXT("TheaterAirPropFilmStrength="), FilmStrength);
			State->PropFilmStrength = FMath::Clamp(static_cast<double>(FilmStrength), 0.0, AirLooks::FilmStrengthMost);
			UE_LOG(LogTheater, Display, TEXT("Air battle: close airscrews as film shows them: on (the Battle rules card's row flyPropFilm, or -TheaterAirPropFilm): close to, each airscrew a see-through veil as dark as its blades cover the ring (never over %.2f, strength %.2f), three soft sweeps turning in it, its tips' paint a ring; a feathered engine's still blades with their painted tips."),
				AirLooks::FilmMost, State->PropFilmStrength);
		}
	}
	return State->PropFilmOn == 1;
}

bool AAirBattle::PropCloudOn()
{
	// The Battle rules card's "Running airscrews seen over bright cloud" (FLandLive's rule "flyPropOverCloud", pass 3 of
	// 15 December 2026): read once a battle, as the first near film disc or far blur disc is made, so that every disc it
	// makes follows it. Without the airscrews' own ink (DiscInk) no screw is found, and the row stays off. Said only when
	// on: off, the battle's log is as it was before.
	if (!State)
	{
		return false;
	}
	if (State->PropCloudOn < 0)
	{
		State->PropCloudOn = DiscInk && FLandLive::RuleNow(TEXT("flyPropOverCloud")) ? 1 : 0;
		if (State->PropCloudOn == 1)
		{
			// (development only: -TheaterAirPropCloud=5.5,0.45,24,2 (how much more of the light behind a ring takes than
			// the film veil, the most it takes, the blades' own grey as a byte, the tips' ring's gain); each one given takes
			// the place of the shipped one)
			double CloudAsked[4] = { AirLooks::CloudGain, AirLooks::CloudMost, static_cast<double>(AirLooks::CloudFloor), AirLooks::CloudTipGain };
			FString CloudWords;
			if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirPropCloud="), CloudWords, false))
			{
				TArray<FString> CloudParts;
				CloudWords.ParseIntoArray(CloudParts, TEXT(","), false);
				for (int32 K = 0; K < CloudParts.Num() && K < 4; ++K)
				{
					if (!CloudParts[K].TrimStartAndEnd().IsEmpty())
					{
						CloudAsked[K] = FCString::Atod(*CloudParts[K]);
					}
				}
			}
			State->PropCloudGain = FMath::Clamp(CloudAsked[0], 0.0, AirLooks::CloudGainMost);
			State->PropCloudMost = FMath::Clamp(CloudAsked[1], 0.0, AirLooks::CloudMostMost);
			State->PropCloudFloor = FMath::Clamp(CloudAsked[2], 0.0, 255.0);
			State->PropCloudTipGain = FMath::Clamp(CloudAsked[3], 0.0, AirLooks::CloudGainMost);
			UE_LOG(LogTheater, Display, TEXT("Air battle: running airscrews seen over bright cloud: on (the Battle rules card's row flyPropOverCloud, or -TheaterAirPropCloud): the film disc close to and the faint disc far off each take a share of the light behind them (gain %.2f, never over %.2f), in the blades' own grey (%.0f), the tips' ring gain %.2f."),
				State->PropCloudGain, State->PropCloudMost, State->PropCloudFloor, State->PropCloudTipGain);
		}
	}
	return State->PropCloudOn == 1;
}

UMaterialInterface* AAirBattle::ScrewHazeInk() const
{
	return State && (State->PropSpinOn == 1 || State->PropBlurOn == 1) ? ScrewHaze.Get() : nullptr;
}

bool AAirBattle::PropBlurOn()
{
	// The Battle rules card's "Far airscrews a faint blur" (FLandLive's rule "flyPropBlur", release 2; Brian, 27 November
	// 2026 01:23:16Z: "yeah the far propellers don't move and dont look good", his picture of the Overview each far B-17's
	// airscrew a big solid disc with a yellow rim, the modeller's blur disc drawn on the far shape's solid ink): read
	// once a battle with PropSpinOn (ShapeFor), so that every shape it makes follows it. Without the airscrews' own ink
	// (DiscInk) no screw is found, and the row stays off. Said only when on: off, the battle's log is as it was before.
	if (!State)
	{
		return false;
	}
	if (State->PropBlurOn < 0)
	{
		State->PropBlurOn = DiscInk && FLandLive::RuleNow(TEXT("flyPropBlur")) ? 1 : 0;
		if (State->PropBlurOn == 1)
		{
			if (!ScrewHaze)
			{
				// (the same see-through ink as "flyPropSpin"'s haze, Tools/build_content.py's M_ScrewHaze)
				if (UMaterialInterface* Haze = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_ScrewHaze.M_ScrewHaze"), nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					ScrewHaze = UMaterialInstanceDynamic::Create(Haze, this);
					ScrewHaze->SetScalarParameterValue(TEXT("Brightness"), 1.0f);
				}
			}
			if (ScrewHaze)
			{
				UE_LOG(LogTheater, Display, TEXT("Air battle: far airscrews a faint blur: on (the Battle rules card's Far airscrews a faint blur, or -TheaterAirPropBlur): past 300 m no solid disc and no still blades, each airscrew a faint grey disc (M_ScrewHaze); close to, the tips' paint is a faint arc."));
			}
			else
			{
				UE_LOG(LogTheater, Warning, TEXT("Air battle: far airscrews a faint blur: on, but /Game/Campaign/Materials/M_ScrewHaze is missing (run Tools/build_content.sh): past 300 m the airscrews stay as before (no faint disc to put in their place); close to, the marks go and the tips' arc is drawn."));
			}
		}
	}
	return State->PropBlurOn == 1;
}

UMaterialInterface* AAirBattle::InkFor(const FString& Shape, bool bCopies) const
{
	// (a shape made with her sheen carries her finish in its first texture coordinate, on her own ink; the silver
	// Mustang's the same; every other the ink it always had: SkinInk on her own mesh, PlaneInk on her far copies)
	if (SheenInk && Shape.Contains(TEXT("|sheen")))
	{
		return bCopies ? SheenCopyInk.Get() : SheenInk.Get();
	}
	if (BareInk && Shape.StartsWith(TEXT("MustangBare:")))
	{
		return bCopies ? BareCopyInk.Get() : BareInk.Get();
	}
	return bCopies ? PlaneInk.Get() : SkinInk();
}

TArray<UMaterialInstanceDynamic*> AAirBattle::AirInks() const
{
	TArray<UMaterialInstanceDynamic*> Out;
	for (UMaterialInstanceDynamic* Each : { SheenInk.Get(), SheenCopyInk.Get(), BareInk.Get(), BareCopyInk.Get() })
	{
		if (Each)
		{
			Out.Add(Each);
		}
	}
	if (bPlaneInksAir)
	{
		for (UMaterialInstanceDynamic* Each : { PlaneInk.Get(), PlaneWornInk.Get() })
		{
			if (Each)
			{
				Out.Add(Each);
			}
		}
	}
	// (the row "flyB17New": her two painted sheets, and the paint laid over them; none with it off)
	for (int32 K = 0; K + 1 < HullInks.Num(); ++K)
	{
		Out.Add(HullInks[K].Get());
	}
	for (const TObjectPtr<UMaterialInstanceDynamic>& Each : HullDirts)
	{
		Out.Add(Each.Get());
	}
	// (and every other painted aircraft's the same, AirBattleSkins.inl; none with them off)
	for (const TPair<FString, TSharedPtr<FSkinSet>>& Each : SkinSets)
	{
		if (Each.Value.IsValid())
		{
			Out.Append(Each.Value->Inks);
			Out.Append(Each.Value->Worn);
		}
	}
	// (and theirs past 300 m, AirBattleFar.inl; none with the row flyFarPaint off)
	for (const TPair<FString, TSharedPtr<FFarSet>>& Each : FarSets)
	{
		if (Each.Value.IsValid())
		{
			Out.Append(Each.Value->Inks);
		}
	}
	return Out;
}

void AAirBattle::SheenSunSet()
{
	SheenSunOn(AirInks());
}

void AAirBattle::SheenSunOn(const TArray<UMaterialInstanceDynamic*>& Inks)
{
	if (Inks.Num() == 0)
	{
		return;
	}
	// (the way to the sun as the deck's shade takes it, without its floor: the guard's "low" reads its height; the fill's
	// alpha, the share it holds back on a face square to the sun, with the row flySkyFill on)
	const FVector Sun = TowardSun().GetSafeNormal();
	const float Hold = State.IsValid() && State->SkyFillOn == 1 ? static_cast<float>(FillSunHold) : 0.0f;
	for (UMaterialInstanceDynamic* Ink : Inks)
	{
		Ink->SetVectorParameterValue(TEXT("SheenSun"), FLinearColor(static_cast<float>(Sun.X), static_cast<float>(Sun.Y), static_cast<float>(Sun.Z), 0.0f));
		Ink->SetVectorParameterValue(TEXT("FillSun"), FLinearColor(static_cast<float>(Sun.X), static_cast<float>(Sun.Y), static_cast<float>(Sun.Z), Hold));
	}
}

void AAirBattle::SkyFillSet(double UnderScale)
{
	// The row "flySkyFill" (AIR-SCENE.md item 102): the light of the two halves of the world round her, the sky above
	// and the deck, sea or ground below, as the day's light where the eye is has them (WeatherAt), on every aircraft ink
	// (AirSheen::FillOf); set only when it has moved enough to see.
	if (!State.IsValid() || State->SkyFillOn != 1 || !bPlaneInksAir)
	{
		return;
	}
	const bool bNight = State->Board.bNight;
	const bool bOverLand = State->Board.Painted();
	AirSheen::FillTune FillNow;
	FillNow.Strength = FillStrength;
	FillNow.Sky = FillSkyShare;
	FillNow.Below = FillBelowShare;
	FillNow.SunHold = FillSunHold;
	FillNow.Mirror = FillMirror;
	AirSheen::Rgb Above, Under;
	AirSheen::FillOf(7.0, WeatherSky, UnderScale * AirSheen::UnderOf(WeatherBounce, bNight), WeatherBounce, bNight, bOverLand, FillNow, Above, Under);
	const FLinearColor SkyNow(static_cast<float>(Above.R), static_cast<float>(Above.G), static_cast<float>(Above.B), 0.0f);
	const FLinearColor BelowNow(static_cast<float>(Under.R), static_cast<float>(Under.G), static_cast<float>(Under.B), 0.0f);
	if (SkyNow.Equals(FillSkyWas, 0.002f) && BelowNow.Equals(FillBelowWas, 0.002f))
	{
		return;
	}
	FillSkyWas = SkyNow;
	FillBelowWas = BelowNow;
	for (UMaterialInstanceDynamic* Ink : AirInks())
	{
		Ink->SetVectorParameterValue(TEXT("FillSky"), SkyNow);
		Ink->SetVectorParameterValue(TEXT("FillBelow"), BelowNow);
	}
	if (FillLogged < 0.0f || FMath::Abs(BelowNow.G - FillLogged) > 0.02f)
	{
		FillLogged = BelowNow.G;
		UE_LOG(LogTheater, Display, TEXT("Air battle: light from the sky and the cloud below on aircraft: sky (%.3f,%.3f,%.3f), below (%.3f,%.3f,%.3f), over %s (the view down %.2f bright, the sky %.2f of a clear day's)."),
			SkyNow.R, SkyNow.G, SkyNow.B, BelowNow.R, BelowNow.G, BelowNow.B, bOverLand ? TEXT("land") : TEXT("sea or stage"), WeatherBounce, WeatherSky);
	}
}

void AAirBattle::GlassLightSet(double UnderScale)
{
	// The row "flyGlass" (AIR-SCENE.md item 112): what the panes mirror, the sky above and the deck, sea or ground below as
	// the day's light where the eye is has them (AirSheen::FillOf at its own numbers, whether the row flySkyFill is on or
	// not), and the sun's glint; set only when it has moved enough to see.
	if (!State.IsValid() || State->GlassOn != 1 || !GlassInk)
	{
		return;
	}
	const bool bNight = State->Board.bNight;
	const bool bOverLand = State->Board.Painted();
	AirSheen::Rgb Above, Under;
	AirSheen::FillOf(7.0, WeatherSky, UnderScale * AirSheen::UnderOf(WeatherBounce, bNight), WeatherBounce, bNight, bOverLand, AirSheen::FillTune(), Above, Under);
	const FLinearColor SkyNow(static_cast<float>(Above.R), static_cast<float>(Above.G), static_cast<float>(Above.B), 0.0f);
	const FLinearColor BelowNow(static_cast<float>(Under.R), static_cast<float>(Under.G), static_cast<float>(Under.B), 0.0f);
	// (the glint as strong as the sun is where the eye is: none under a whole deck, none by night)
	const FVector Sun = TowardSun().GetSafeNormal();
	const FLinearColor SunNow(static_cast<float>(Sun.X), static_cast<float>(Sun.Y), static_cast<float>(Sun.Z), bNight ? 0.0f : static_cast<float>(GlassGlint * FMath::Clamp(static_cast<double>(WeatherSun), 0.0, 1.0)));
	if (SkyNow.Equals(GlassSkyWas, 0.002f) && BelowNow.Equals(GlassBelowWas, 0.002f) && SunNow.Equals(GlassSunWas, 0.002f))
	{
		return;
	}
	GlassSkyWas = SkyNow;
	GlassBelowWas = BelowNow;
	GlassSunWas = SunNow;
	GlassInk->SetVectorParameterValue(TEXT("GlassSky"), SkyNow);
	GlassInk->SetVectorParameterValue(TEXT("GlassBelow"), BelowNow);
	GlassInk->SetVectorParameterValue(TEXT("GlassSun"), SunNow);
}

FString AAirBattle::FileFor(const FString& Model) const
{
	// The battle's model names (the unit table's, and the carrier aircraft's), as the miniature kit knows them.
	static const TMap<FString, FString> Known = {
		{ TEXT("B5N"), TEXT("Kate") }, { TEXT("D3A"), TEXT("Val") }, { TEXT("SBD"), TEXT("Dauntless") }, { TEXT("TBD"), TEXT("Devastator") },
		{ TEXT("TBF"), TEXT("Avenger") }, { TEXT("F4F"), TEXT("Wildcat") }, { TEXT("G4M"), TEXT("Betty") }, { TEXT("A6M"), TEXT("Zero") },
		{ TEXT("P40"), TEXT("Warhawk") }, { TEXT("B-17"), TEXT("B17") }, { TEXT("P-40"), TEXT("Warhawk") },
		// (the three fighters the modeller had made that the battle could not find by the names a record gives them)
		{ TEXT("F6F"), TEXT("Hellcat") }, { TEXT("Me 262"), TEXT("Me262") }, { TEXT("C.202"), TEXT("C202") }, { TEXT("MC.202"), TEXT("C202") },
		// (the land bombers: Japan's two, and Italy's, her rebuilt file in since 23 November)
		{ TEXT("G3M"), TEXT("Nell") }, { TEXT("SM.79"), TEXT("SM79") },
		// (the modeller's four of 23 November, by the marks the rules give them: the rules' own names are the files')
		{ TEXT("Pe-2"), TEXT("Pe2") }, { TEXT("LeO 451"), TEXT("LeO451") }, { TEXT("D.520"), TEXT("D520") },
	};
	// (the Battle rules card's "Finer B-17", as this battle read it when it began: its B-17s drawn from the newer file,
	// B17Fine.json, as a model of its own name, so that every reader of the file by that name and every shape kept by it
	// for the run (AirParts::Shapes, the miniature kit's, the earned colours', the nose-art panels') is the newer one's;
	// with the row off, the name and every one of them is what it always was)
	const bool bFine = State && State->B17FineOn == 1;
	// (and its "Finer bombers and attack aircraft", row flyPlanesFine: the He 111, the Stuka, the Sturmovik and the plain
	// bomber, a nation's stand-in among them, the Lancaster, the Dauntless, the Kate and the Val, drawn from their newer files the same way: AirShow::FinePlaneFileOf)
	const bool bPlanesFine = State && State->PlanesFineOn == 1;
	// (and its "Silver Mustang": every Mustang drawn from MustangBare.json, her bare metal file, the same way, from the
	// month her file's natural metal scheme stands (with the campaign's one look, every month); with the row off, her
	// file not read, or before that month, the name is what it always was)
	const bool bBare = BareStands();
	// (and its "New B-17", row flyB17New: the B-17 of 22 December in the finer one's place, by the same call, FileOf)
	const FString* Named = Known.Find(Model);
	const FString Filed = bFine ? AirParts::Wide(AirShow::FileOf(AirParts::Narrow(Named ? *Named : Model), true)) : Named ? *Named : Model;
	const FString Name = bBare && Filed == TEXT("Mustang") ? FString(TEXT("MustangBare")) : Filed;
	return bPlanesFine ? AirParts::Wide(AirShow::FinePlaneFileOf(AirParts::Narrow(Name), true)) : Name;
}

bool AAirBattle::BareStands() const
{
	return State && State->MustangMetalOn == 1 && BareNow && (::UnitTable::OneLook() || (BareFromMonth >= 0 && ::UnitTable::Month() >= BareFromMonth));
}

FString AAirBattle::ModelFor(const FString& Model, const FString& Nation, bool bFighter) const
{
	// (the row ownmachines, Campaign/OwnMachines.h, as this battle read it when it began: a country's plain fighter or bomber is
	// a type it had, by that type's name from here on. Its own nation's word is taken off the name with it: "Fighter:GRE" with
	// "GRE" put after it asked for the paint and the roundel of a country called "GRE:GRE", and got a white disc)
	if (const std::string OwnMachine = AirShow::OwnMachineOf(AirParts::Narrow(Model), AirParts::Narrow(Nation)); !OwnMachine.empty())
	{
		return ModelFor(AirParts::Wide(OwnMachine), Nation, bFighter);
	}
	// A sculpted model of the name (FileFor's) where Content/Models has one, else the nation's plain fighter or bomber in its
	// paint. Kept for the run, by the rows that change the file.
	static TMap<FString, FString> Found;
	const bool bFine = State && State->B17FineOn == 1;
	const bool bPlanesFine = State && State->PlanesFineOn == 1;
	const bool bBare = BareStands();
	const FString Asked = Model + TEXT("|") + Nation + (bFighter ? TEXT("|f") : TEXT("|b")) + (!bFine ? TEXT("") : AirShow::NewB17() ? TEXT("|new") : TEXT("|fine")) + (bPlanesFine ? TEXT("|planes") : TEXT("")) + (bBare ? TEXT("|bare") : TEXT(""));
	if (const FString* Answered = Found.Find(Asked))
	{
		return *Answered;
	}
	const FString Drawn = FileFor(Model);
	FMiniatureMesh Probe;
	const FString Out = !Drawn.IsEmpty() && Probe.Vehicle(Drawn + TEXT(":") + Nation, FVector::ZeroVector, 1.0, 0.0, false)
		? Drawn + TEXT(":") + Nation : (bFighter ? TEXT("Fighter:") : bPlanesFine ? TEXT("BomberFine:") : TEXT("Bomber:")) + Nation;
	Found.Add(Asked, Out);
	return Out;
}

namespace AirParts
{
	/** An aircraft's shape, built once at its true size with its middle at its own origin; each aircraft has its own
	 * mesh of it. */
	struct FShape
	{
		TArray<FVector> Points;
		TArray<int32> Triangles;
		TArray<FVector> Normals;
		TArray<FColor> Colors;
		/** Which points a group's earned colours painted (1; 2 a new corner in her own paint), one a point: only on a near
		 * shape of the row "flyB17New" that wears them (UnitColoursLay), else empty. */
		TArray<uint8> Earned;
		/** Her own finish a point, carried in the mesh's first texture coordinate (the rows "flyB17Sheen" and
		 * "flyMustangMetal": Battle/AirSheen's Carry, U her roughness below 0.9, V her metal); empty for every other shape
		 * and with the rows off. Drawn only where it is one a point (UvOf). */
		TArray<FVector2D> Sheen;
		/** Its airscrews, their blades taken out of the shape to turn as discs of their own (in the shape's frame). */
		struct FScrewAt
		{
			FVector Hub = FVector::ZeroVector;
			double Radius = 0.0;
			int32 Blades = 3;
			/** Its tips' paint as the file gives it (the row "flyPropBlur", AirScrew::TipColour; alpha 0: none, no arc). */
			FColor Tip = FColor(0, 0, 0, 0);
		};
		TArray<FScrewAt> Screws;
		/** A far shape stripped with the row "flyPropBlur" on: its airscrews drawn as the faint grey disc
		 * (AirScrew::MakeBlurDisc), not "flyPropSpin"'s haze. */
		bool bBlurDisc = false;
		/** And with the row "flyPropOverCloud" on as well: that disc as AirLooks::MakeCloudBlurDisc draws it, by CloudVeil
		 * (its share of the light behind it read over a bright cloud deck). */
		bool bCloudVeil = false;
		AirLooks::CloudLaw CloudVeil;
		/** Its bomb bay (the modeller's batch of 21 November: the file's near.part and parts): each door's triangles,
		 * taken out of the near shape to turn about its hinge (Pivot, Axis, at most Most degrees), and the load racked
		 * in the bay, hidden once her stick begins to fall. In the shape's frame. */
		struct FPiece
		{
			TArray<FVector> Points, Normals;
			TArray<int32> Triangles;
			TArray<FColor> Colors;
			TArray<FVector2D> Sheen;
			/** (the panes and their lining) which of the shape's points each was. */
			TArray<int32> From;
			FVector Pivot = FVector::ZeroVector, Axis = FVector::ForwardVector;
			double Most = 85.0;
		};
		TArray<FPiece> Doors;
		FPiece Racked;
		/** A far shape's airscrews' blades, one piece a screw as Screws (the row "flyPropSpin": taken out of the far shape
		 * with its blur disc, TakeFarScrews), drawn standing still for an engine stopped and feathered. */
		TArray<FPiece> StillBlades;
		/** The row "flyGlass" (Battle/AirGlass.h): the near shape's panes, taken out of it to be drawn see-through, and the
		 * walls about them drawn a second time facing in. Empty with the row off, and for a file with nobody behind its
		 * glass. */
		FPiece Panes, Lining;
		/** The row "flyGunsTurn" (Battle/AirTurret.h): her gun positions by the file's own law, and each one's triangles,
		 * taken out of the near shape to turn: a turret's own points first, its guns' from GunsFrom on; and which of the
		 * panes above turn with one (their place among the panes' points, the mount, and whether they lift with its guns).
		 * Empty with the row off. */
		struct FGunPane
		{
			int32 Point = 0, Mount = 0;
			bool bLifts = false;
		};
		AirTurret::File GunLaw;
		TArray<FPiece> Guns;
		TArray<int32> GunsFrom;
		TArray<FGunPane> GunPanes;
		/** Its kill slots, for an ace's victories (the file's tally.kills; AirBattleTally.cpp): read when an ace first
		 * needs them, from its file (Kind) as its points were brought in (Middle, Fit). */
		FAirTallySide Kills;
		bool bKillsRead = false;
		FString Kind;
		/** (AirBattleSkins.inl) A near shape whose aircraft is drawn by painted meshes in its place: whose, as ModelFor names
		 * her ("Bf109:GER"). Empty for every other shape, the new B-17's too. */
		FString Skin;
		FVector Middle = FVector::ZeroVector;
		double Fit = 1.0;
		/** Where her type's number stands on her, in this shape's frame, and which of its points draw it (item 138). */
		TArray<FMiniatureMesh::FNumberAt> Numbers;
	};

	static TMap<FString, FShape>& Shapes()
	{
		static TMap<FString, FShape> Kept;
		return Kept;
	}

	static FShape ShapeOf(const FMiniatureMesh& Made, const FVector& Middle, double Fit)
	{
		FShape Fresh;
		Fresh.Points.Reserve(Made.Vertices.Num());
		for (const FVector& Point : Made.Vertices)
		{
			Fresh.Points.Add((Point - Middle) * Fit);
		}
		Fresh.Triangles = Made.Triangles;
		Fresh.Normals = Made.Normals;
		Fresh.Colors = Made.Colors;
		for (const FMiniatureMesh::FNumberAt& Each : Made.Numbers)
		{
			Fresh.Numbers.Add(FMiniatureMesh::FNumberAt{ Each.First, Each.End, (Each.Where - Middle) * Fit, Each.Facing, Each.High * Fit });
		}
		return Fresh;
	}

	/**
	 * An aircraft's own finish onto a shape just made from her file (the rows "flyB17Sheen" and "flyMustangMetal"): the
	 * shape's point K is her file's point K (the miniature kit lays one point a file point, in order, her markings after
	 * them), so point K takes Own's gloss and metal at K, its sheen shallower by the light her corner keeps (Shade, her
	 * file's baked shade, at the row flyPlaneShade's strength: AirLooks::ShadeKept; with that row off, or no shade, all of
	 * it), and each point past her file's (her marks) Marks; with the row flyPlaneGrit on, each shallower again by the share
	 * of her shine the point keeps under its dirt (GritShine, the miniatures' FMiniatureMesh::GritShine of the mesh the shape
	 * was made from: point for point the same). Her colour is never touched here: the miniatures darken it
	 * once by the same shade (one ink a plane, no double darkening). Nothing unless Own is of one size and the shape holds
	 * at least as many points.
	 */
	static void SheenOnto(FShape& Shape, const AirSheen::Level& Own, const std::vector<float>& Shade, double ShadeStrength, const AirSheen::Carried& Marks, const TArray<float>& GritShine)
	{
		const size_t Count = Own.Count();
		if (Count == 0 || Own.Metal.size() != Count || Shape.Points.Num() < static_cast<int32>(Count))
		{
			return;
		}
		const bool bShaded = ShadeStrength > 0.0 && Shade.size() == Count;
		Shape.Sheen.SetNum(Shape.Points.Num());
		for (int32 K = 0; K < Shape.Points.Num(); ++K)
		{
			const size_t At = static_cast<size_t>(K);
			// (the row flyPlaneGrit: soot and grime are matt, so her sheen is shallower again by the share of her shine the
			// point keeps under its dirt, a mark's by the skin under it; no list, the row off: all of it, as before)
			const double Dirty = GritShine.IsValidIndex(K) ? static_cast<double>(GritShine[K]) : 1.0;
			AirSheen::Carried C = At < Count ? AirSheen::Carry(Own.Gloss[At], Own.Metal[At], (bShaded ? AirLooks::ShadeKept(Shade[At], ShadeStrength) : 1.0) * Dirty) : Marks;
			if (At >= Count && Dirty < 1.0)
			{
				C.U *= static_cast<float>(FMath::Sqrt(Dirty));
			}
			Shape.Sheen[K] = FVector2D(C.U, C.V);
		}
	}

	/** A shape's first texture coordinate as drawn: its sheen where it is one a point, else none (as every shape had). */
	static const TArray<FVector2D>& UvOf(const TArray<FVector2D>& Carried, int32 Points)
	{
		static const TArray<FVector2D> None;
		return Carried.Num() == Points && Points > 0 ? Carried : None;
	}

	// (Waste, 25 December 2026.) Read at each of a shape's readers, on the game's thread: a battle's shapes are made
	// under its opening's black, so a change shows at the next battle's opening.
	static TAutoConsoleVariable<int32> CVarAirFileOnce(
		TEXT("tc.Speed.AirFileOnce"), 0,
		TEXT("0 (as it comes): as an air battle's shapes are made, each reader of an aircraft's parts (airscrews, blur discs, glass, guns, the bay) reads her whole model file for itself, megabytes of it up to seven times a shape, and the bay's reader builds the whole text into a tree for two small fields. 1: the file's text is read once a shape and the bay's two fields are found in it (Battle/ModelText); the shapes made are the same. The opening's log line gives the time (\"aircraft shapes made ready under the opening's black ... in N ms\")."),
		ECVF_Default);

	static bool AirFileOnce()
	{
		return CVarAirFileOnce.GetValueOnGameThread() != 0;
	}

	/**
	 * (Waste, 25 December 2026; tc.Speed.AirFileOnce, 0 as it comes.) An aircraft's file for the readers below. Each
	 * of them read the whole file for itself (megabytes, into a wide string and back into bytes), up to seven times
	 * for one shape, and the bay's reader then built the whole text into a tree to look at two small fields of it: a
	 * tenth to a quarter of a second for one aircraft, under the opening's black. With the switch on the text is read
	 * once a shape, as its bytes, and the bay's reader finds its two fields in it (Battle/ModelText).
	 *
	 * The text is what each reader made before, byte for byte. Where a file is not plain letters and figures all
	 * through (a byte order mark, a letter outside ASCII, a nought), it is read the long way, as before.
	 */
	static bool PlainFileText(const FString& Path, std::string& Out, bool& bOutPlain)
	{
		TArray<uint8> Bytes;
		bOutPlain = false;
		Out.clear();
		if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent))
		{
			return false;
		}
		uint8 Bits = 0;
		bool bNought = false;
		for (const uint8 Byte : Bytes)
		{
			Bits |= Byte;
			bNought |= Byte == 0;
		}
		bOutPlain = (Bits & 0x80) == 0 && !bNought;
		if (bOutPlain && Bytes.Num() > 0)
		{
			Out.assign(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num()));
		}
		return true;
	}

	/** The two files' texts kept while one shape is made: its near file and, with -TheaterOldVehicles, its far one. */
	struct FModelFileTexts
	{
		FString Paths[2];
		std::shared_ptr<const std::string> Texts[2];
		int32 Next = 0;
	};
	static FModelFileTexts& ModelFileTexts()
	{
		static FModelFileTexts Kept;
		return Kept;
	}

	/** The text of the model file at Path, or nothing where there is no such file. On the game's thread. Whoever asks
	 * holds what he is given, so it is his to read to his end whatever is asked after. */
	static std::shared_ptr<const std::string> ModelFileText(const FString& Path)
	{
		if (!AirFileOnce())
		{
			// (as before: the whole file read and turned for whoever asks, and nothing kept)
			FString Text;
			if (!FFileHelper::LoadFileToString(Text, *Path))
			{
				return nullptr;
			}
			return std::make_shared<const std::string>(TCHAR_TO_UTF8(*Text));
		}
		FModelFileTexts& Kept = ModelFileTexts();
		for (int32 K = 0; K < 2; ++K)
		{
			if (Kept.Texts[K] && Kept.Paths[K] == Path)
			{
				return Kept.Texts[K];
			}
		}
		std::string Plain;
		bool bPlain = false;
		if (!PlainFileText(Path, Plain, bPlain))
		{
			return nullptr;
		}
		std::shared_ptr<const std::string> Read;
		if (bPlain)
		{
			Read = std::make_shared<const std::string>(MoveTemp(Plain));
		}
		else
		{
			FString Text;
			if (!FFileHelper::LoadFileToString(Text, *Path))
			{
				return nullptr;
			}
			Read = std::make_shared<const std::string>(TCHAR_TO_UTF8(*Text));
		}
		Kept.Paths[Kept.Next] = Path;
		Kept.Texts[Kept.Next] = Read;
		Kept.Next = 1 - Kept.Next;
		return Read;
	}

	/** The shape is made: its files' texts are let go (AAirBattle::ShapeFor). */
	static void ForgetModelFileTexts()
	{
		FModelFileTexts& Kept = ModelFileTexts();
		for (int32 K = 0; K < 2; ++K)
		{
			Kept.Texts[K].reset();
			Kept.Paths[K].Empty();
		}
	}

	/**
	 * What the bay's reader asks of an aircraft's file: its "parts", and of its near shape which part each point is of
	 * ("near": {"part": [...]}). False where the file has not both, as before.
	 *
	 * With tc.Speed.AirFileOnce on, the short way: the two fields found in the file's text and read alone, the parts
	 * by the engine's own reader as before, the points' parts as the plain whole numbers they are written as. A
	 * value's text read alone is the value the whole tree held, so what comes of it is the same. Where the text is not
	 * surely what it seems (ModelText says Unsure), the long way.
	 *
	 * One thing the short way does not do: it does not read the rest of the file, so it cannot refuse a file for a
	 * fault somewhere else in it, as the tree did. Every model file with a bay is read whole by a strict reader in
	 * tests/waste-air-model-text.test.ts, so that there is none such in a build; and a file the engine's reader
	 * refuses gives no sculpted model either (ReadModelFile reads it with the same reader).
	 *
	 * The long way, and with the switch off, is the bay's reader as it was: the whole file into a tree.
	 */
	static bool BayOf(const FString& Kind, TSharedPtr<FJsonObject>& OutHeld, const TArray<TSharedPtr<FJsonValue>>*& OutParts, TArray<int32>& OutPart)
	{
		OutParts = nullptr;
		OutPart.Reset();
		const FString Path = FPaths::ProjectContentDir() / TEXT("Models") / (Kind + TEXT(".json"));
		if (AirFileOnce())
		{
			const std::shared_ptr<const std::string> Held = ModelFileText(Path);
			if (!Held)
			{
				return false;
			}
			const std::string& FileText = *Held;
			const ModelText::Span Whole = ModelText::Top(FileText);
			ModelText::Span PartsAt, NearAt, PartAt;
			const ModelText::Found HasParts = ModelText::Field(FileText, Whole, "parts", PartsAt);
			const ModelText::Found HasNear = HasParts == ModelText::Found::One ? ModelText::Field(FileText, Whole, "near", NearAt) : ModelText::Found::Unsure;
			const ModelText::Found HasPart = HasNear == ModelText::Found::One ? ModelText::Field(FileText, NearAt, "part", PartAt) : ModelText::Found::Unsure;
			if (HasParts == ModelText::Found::None || HasNear == ModelText::Found::None || HasPart == ModelText::Found::None)
			{
				return false; // (the object is whole and has no such field: whole or not, the tree gave no bay either)
			}
			if (HasPart == ModelText::Found::One)
			{
				const FString PartsText = TEXT("{\"parts\":") + Wide(FileText.substr(PartsAt.Begin, PartsAt.Size())) + TEXT("}");
				if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(PartsText), OutHeld) || !OutHeld.IsValid() || !OutHeld->TryGetArrayField(TEXT("parts"), OutParts))
				{
					return false;
				}
				std::vector<int> Plain;
				if (ModelText::PlainInts(FileText, PartAt, Plain))
				{
					OutPart.Append(Plain.data(), static_cast<int32>(Plain.size()));
					return true;
				}
				// (not all plain whole numbers: each read by the engine's reader, as before)
				TSharedPtr<FJsonObject> PartHeld;
				const TArray<TSharedPtr<FJsonValue>>* PartList = nullptr;
				const FString PartText = TEXT("{\"part\":") + Wide(FileText.substr(PartAt.Begin, PartAt.Size())) + TEXT("}");
				if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(PartText), PartHeld) || !PartHeld.IsValid() || !PartHeld->TryGetArrayField(TEXT("part"), PartList))
				{
					return false;
				}
				OutPart.Reserve(PartList->Num());
				for (const TSharedPtr<FJsonValue>& Value : *PartList)
				{
					OutPart.Add(static_cast<int32>(Value->AsNumber()));
				}
				return true;
			}
			// (Unsure: the long way)
		}
		// The long way, as the bay's reader was.
		FString Text;
		const TSharedPtr<FJsonObject>* Near = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* PartOf = nullptr;
		if (!FFileHelper::LoadFileToString(Text, *Path)
			|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), OutHeld) || !OutHeld.IsValid()
			|| !OutHeld->TryGetArrayField(TEXT("parts"), OutParts) || !OutHeld->TryGetObjectField(TEXT("near"), Near) || !(*Near)->TryGetArrayField(TEXT("part"), PartOf))
		{
			return false;
		}
		OutPart.Reserve(PartOf->Num());
		for (const TSharedPtr<FJsonValue>& Value : *PartOf)
		{
			OutPart.Add(static_cast<int32>(Value->AsNumber()));
		}
		return true;
	}

	/**
	 * A sculpted aircraft's airscrews (Battle/AirScrew), found by the paints its file gives the points the model was made
	 * from, in order: their blades are taken out of its near shape, which turns them as discs. Read wrong (its points
	 * not in the file's order, a screw that is not one) and the blades stay where they are, standing still. The blades'
	 * painted marks always go with them (AirScrew's BladeDecals: the finer B-17's and the Wellington's 84 a screw; a
	 * named mend of a fault in his game, 27 November 2026: left behind, they stood still half the radius out in the
	 * turning disc, and on the close B-17 read as a red disc in a white ring under the wing root and two red marks under
	 * the chin, the art director's P48 find). With the row "flyPropBlur" on (bPropBlur) each screw is also given its
	 * tips' paint (TipColour) for the disc's arc.
	 */
	static void TakeScrews(FShape& Shape, const FMiniatureMesh& Made, const FString& Kind, const FVector& Middle, double Fit, double U, bool bPropBlur = false)
	{
		const std::shared_ptr<const std::string> Held = ModelFileText(FPaths::ProjectContentDir() / TEXT("Models") / (Kind + TEXT(".json")));
		if (!Held)
		{
			return;
		}
		const std::string& FileText = *Held;
		const std::vector<int> Paints = AirScrew::NearPaints(FileText);
		const AirScrew::PaintsAre Are = AirScrew::PaintKinds(FileText);
		if (Paints.empty() || static_cast<int32>(Paints.size()) > Made.Vertices.Num() || Shape.Triangles.Num() != Made.Triangles.Num())
		{
			return;
		}
		std::vector<AirScrew::Vec3> Points;
		std::vector<bool> Blade(Paints.size(), false);
		Points.reserve(Paints.size());
		for (size_t K = 0; K < Paints.size(); ++K)
		{
			const FVector& P = Made.Vertices[static_cast<int32>(K)];
			Points.push_back({ P.X, P.Y, P.Z });
			Blade[K] = Are.IsBlade(Paints[K]);
		}
		const std::vector<int> Triangles(Made.Triangles.GetData(), Made.Triangles.GetData() + Made.Triangles.Num());
		const AirScrew::Found Found = AirScrew::Find(Points, Blade, Triangles);
		if (Found.Screws.empty())
		{
			return;
		}
		for (const AirScrew::Screw& S : Found.Screws)
		{
			const double Metres = S.Radius / U;
			if (FMath::Abs(S.Axis.X) < 0.98 || Metres < 0.9 || Metres > 2.4 || S.Blades < 2 || S.Blades > 4)
			{
				return;
			}
		}
		TArray<int32> Kept;
		Kept.Reserve(Shape.Triangles.Num());
		// (the blades' painted marks in the discs go with the blades, row or no row: the blade marks mend; the row
		// "flyPropBlur": the tips' paint, off none)
		const std::vector<bool> Marks = AirScrew::BladeDecals(Points, Paints, Are, Triangles, Found.Screws);
		unsigned char Tip[3] = { 0, 0, 0 };
		bool bTip = false;
		if (bPropBlur)
		{
			bTip = AirScrew::TipColour(FileText, Paints, Tip);
		}
		// (the blades go, and with them the model's own painted blur disc where it has one: the turning disc stands
		// in for both, and the blur would draw solid here)
		auto IsBlur = [&](int32 Point) { return Point >= 0 && static_cast<size_t>(Point) < Paints.size() && Are.IsBlur(Paints[static_cast<size_t>(Point)]); };
		for (int32 T = 0; T + 2 < Shape.Triangles.Num(); T += 3)
		{
			const bool bBlur = IsBlur(Made.Triangles[T]) && IsBlur(Made.Triangles[T + 1]) && IsBlur(Made.Triangles[T + 2]);
			const bool bMark = !Marks.empty() && Marks[static_cast<size_t>(T / 3)];
			if (!Found.BladeTriangle[static_cast<size_t>(T / 3)] && !bBlur && !bMark)
			{
				Kept.Append({ Shape.Triangles[T], Shape.Triangles[T + 1], Shape.Triangles[T + 2] });
			}
		}
		Shape.Triangles = MoveTemp(Kept);
		for (const AirScrew::Screw& S : Found.Screws)
		{
			FShape::FScrewAt At;
			At.Hub = (FVector(S.Hub.X, S.Hub.Y, S.Hub.Z) - Middle) * Fit;
			At.Radius = S.Radius * Fit;
			At.Blades = S.Blades;
			if (bTip)
			{
				At.Tip = FColor(Tip[0], Tip[1], Tip[2], 255);
			}
			Shape.Screws.Add(At);
		}
	}

	/**
	 * (the row "flyPropSoft", Battle/AirLooks.h) The modeller's own blur disc taken out of a shape whose airscrews are not
	 * turned (near: its screws not found; far: the rows that strip it off, M_ScrewHaze missing, or its far screws not its
	 * near ones): on the aircraft's solid ink it is a black disc with a yellow rim, bigger than the blades. Its blades stay,
	 * standing still, as before. Only a shape whose triangles are still its mesh's, one for one. True when any went.
	 */
	static bool TakeBlurOnly(FShape& Shape, const FMiniatureMesh& Mesh, const FString& Kind, bool bFarMesh)
	{
		static const bool bOldVehicles = FParse::Param(FCommandLine::Get(), TEXT("TheaterOldVehicles"));
		FString Path = FPaths::ProjectContentDir() / TEXT("Models") / (Kind + TEXT(".json"));
		if (bFarMesh && bOldVehicles && FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Models") / TEXT("Old") / (Kind + TEXT(".json"))))
		{
			Path = FPaths::ProjectContentDir() / TEXT("Models") / TEXT("Old") / (Kind + TEXT(".json"));
		}
		const std::shared_ptr<const std::string> Held = Shape.Triangles.Num() != Mesh.Triangles.Num() ? nullptr : ModelFileText(Path);
		if (!Held)
		{
			return false;
		}
		const std::string& FileText = *Held;
		const std::vector<int> Paints = bFarMesh ? AirScrew::FarPaints(FileText) : AirScrew::NearPaints(FileText);
		const AirScrew::PaintsAre Are = AirScrew::PaintKinds(FileText);
		if (Paints.empty() || static_cast<int32>(Paints.size()) > Mesh.Vertices.Num())
		{
			return false;
		}
		const std::vector<int> Triangles(Mesh.Triangles.GetData(), Mesh.Triangles.GetData() + Mesh.Triangles.Num());
		const std::vector<bool> Blur = AirLooks::BlurOnly(Paints, Are, Triangles);
		TArray<int32> Kept;
		Kept.Reserve(Shape.Triangles.Num());
		for (int32 T = 0; T + 2 < Shape.Triangles.Num(); T += 3)
		{
			if (!Blur[static_cast<size_t>(T / 3)])
			{
				Kept.Append({ Shape.Triangles[T], Shape.Triangles[T + 1], Shape.Triangles[T + 2] });
			}
		}
		if (Kept.Num() == Shape.Triangles.Num())
		{
			return false;
		}
		Shape.Triangles = MoveTemp(Kept);
		return true;
	}

	/**
	 * A sculpted aircraft's airscrews taken out of its far shape too (the row "flyPropSpin"; Battle/AirScrew's
	 * StripScrews): the far mesh's blades, found as the near mesh's are, and its modeller's blur disc (drawn solid in a far
	 * mesh: its "clear" is not read), leave the shape; each screw's blades are kept apart for an engine feathered, and the
	 * near shape's screws given it, for the copies' haze. Its far screws not the near ones (as many, each hub within a
	 * twentieth of its radius: on every aircraft in Content/Models they are) and the shape is left as it was: false.
	 */
	static bool TakeFarScrews(FShape& Away, const FMiniatureMesh& Far, const FShape& Near, const FString& Kind, const FVector& Middle, double Fit)
	{
		// (the file the far mesh itself was read from: with -TheaterOldVehicles, Models/Old's where one is kept, as
		// FMiniatureMesh reads it; the near screws' file and this one not the same model, SameScrews leaves the shape be)
		static const bool bOldVehicles = FParse::Param(FCommandLine::Get(), TEXT("TheaterOldVehicles"));
		FString Path = FPaths::ProjectContentDir() / TEXT("Models") / (Kind + TEXT(".json"));
		if (bOldVehicles && FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Models") / TEXT("Old") / (Kind + TEXT(".json"))))
		{
			Path = FPaths::ProjectContentDir() / TEXT("Models") / TEXT("Old") / (Kind + TEXT(".json"));
		}
		const std::shared_ptr<const std::string> Held = Near.Screws.Num() == 0 ? nullptr : ModelFileText(Path);
		if (!Held)
		{
			return false;
		}
		const std::string& FileText = *Held;
		const std::vector<int> Paints = AirScrew::FarPaints(FileText);
		const AirScrew::PaintsAre Are = AirScrew::PaintKinds(FileText);
		if (Paints.empty() || static_cast<int32>(Paints.size()) > Far.Vertices.Num() || Away.Triangles.Num() != Far.Triangles.Num() || Away.Points.Num() != Far.Vertices.Num())
		{
			return false;
		}
		std::vector<AirScrew::Vec3> Points;
		Points.reserve(Paints.size());
		for (size_t K = 0; K < Paints.size(); ++K)
		{
			const FVector& P = Far.Vertices[static_cast<int32>(K)];
			Points.push_back({ P.X, P.Y, P.Z });
		}
		const std::vector<int> Triangles(Far.Triangles.GetData(), Far.Triangles.GetData() + Far.Triangles.Num());
		const AirScrew::Stripped Cut = AirScrew::StripScrews(Points, Paints, Are, Triangles);
		// (the far screws in the shape's frame, as the near ones were brought in)
		std::vector<AirScrew::Screw> Wanted, Found;
		for (const FShape::FScrewAt& At : Near.Screws)
		{
			AirScrew::Screw S;
			S.Hub = { At.Hub.X, At.Hub.Y, At.Hub.Z };
			S.Radius = At.Radius;
			S.Blades = At.Blades;
			Wanted.push_back(S);
		}
		for (const AirScrew::Screw& Each : Cut.Screws)
		{
			AirScrew::Screw S = Each;
			const FVector Hub = (FVector(Each.Hub.X, Each.Hub.Y, Each.Hub.Z) - Middle) * Fit;
			S.Hub = { Hub.X, Hub.Y, Hub.Z };
			S.Radius = Each.Radius * Fit;
			Found.push_back(S);
		}
		const std::vector<int> Which = AirScrew::SameScrews(Wanted, Found);
		if (Which.empty() || Cut.Drop.size() * 3 != static_cast<size_t>(Away.Triangles.Num()))
		{
			return false;
		}
		TArray<FShape::FPiece> Still;
		Still.SetNum(Near.Screws.Num());
		for (size_t J = 0; J < Cut.Blades.size(); ++J)
		{
			FShape::FPiece& Piece = Still[Which[J]];
			TMap<int32, int32> Into;
			for (const int T : Cut.Blades[J])
			{
				for (int32 C = 0; C < 3; ++C)
				{
					const int32 Point = Away.Triangles[T * 3 + C];
					if (const int32* Have = Into.Find(Point))
					{
						Piece.Triangles.Add(*Have);
						continue;
					}
					const int32 Made = Piece.Points.Add(Away.Points[Point]);
					Piece.Normals.Add(Away.Normals.IsValidIndex(Point) ? Away.Normals[Point] : FVector::UpVector);
					Piece.Colors.Add(Away.Colors.IsValidIndex(Point) ? Away.Colors[Point] : FColor(22, 22, 22));
					Into.Add(Point, Made);
					Piece.Triangles.Add(Made);
				}
			}
		}
		TArray<int32> Kept;
		Kept.Reserve(Away.Triangles.Num());
		for (int32 T = 0; T + 2 < Away.Triangles.Num(); T += 3)
		{
			if (!Cut.Drop[static_cast<size_t>(T / 3)])
			{
				Kept.Append({ Away.Triangles[T], Away.Triangles[T + 1], Away.Triangles[T + 2] });
			}
		}
		Away.Triangles = MoveTemp(Kept);
		Away.Screws = Near.Screws;
		Away.StillBlades = MoveTemp(Still);
		return true;
	}

	/**
	 * A bomber's bay (Battle/AirShow's doors, Brian 21 November 05:44Z "add working doors in release 1"): the parts its
	 * file names bay.port and bay.starboard (kind turn) and bombs, read point by point from near.part, are taken out of
	 * the near shape into pieces of their own; the rest stays. Read wrong (no parts, a count that does not match, not
	 * two doors) and the shape is left as it was, its bay drawn shut.
	 */
	/**
	 * A model's kill slots (its file's tally.kills, the modeller's: each [x, y, z, nx, ny, nz] in the file's axes, x
	 * forward and y to the right), brought into the shape's frame as its points were; with the paint under each (the
	 * paint with the most of her skin about it, at its own colour) and whether that paint is light; and, where the file has them, the
	 * ace's name line (tally.name) and the rudder's bars (tally.rudder). Nothing where the file has none.
	 */
	/** A list of whole numbers in a model file's near mesh ("near":{"blend":[...]}), read from the text as
	 * AirScrew::NearPaints reads its paints; empty where the near mesh has none (the far mesh's is never taken). */
	static std::vector<int> NearNumbers(const std::string& FileText, const char* Name)
	{
		std::vector<int> Out;
		const size_t Near = FileText.find("\"near\":{");
		if (Near == std::string::npos)
		{
			return Out;
		}
		const size_t Far = FileText.find("\"far\":{", Near);
		const size_t At = FileText.find(std::string("\"") + Name + "\":[", Near);
		if (At == std::string::npos || (Far != std::string::npos && At > Far))
		{
			return Out;
		}
		const size_t Open = FileText.find('[', At);
		const size_t Close = FileText.find(']', Open);
		if (Close == std::string::npos)
		{
			return Out;
		}
		const char* Read = FileText.c_str() + Open + 1;
		const char* End = FileText.c_str() + Close;
		while (Read < End)
		{
			char* Next = nullptr;
			const long Value = std::strtol(Read, &Next, 10);
			if (Next == Read)
			{
				++Read;
				continue;
			}
			Out.push_back(static_cast<int>(Value));
			Read = Next;
		}
		return Out;
	}

	static void TakeTally(FShape& Shape, const FString& Kind, const FVector& Middle, double Fit, double U)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Models") / (Kind + TEXT(".json")))))
		{
			return;
		}
		// (only the tally's own object is read: the file is megabytes of points)
		const int32 Key = Text.Find(TEXT("\"tally\""));
		const int32 Open = Key == INDEX_NONE ? INDEX_NONE : Text.Find(TEXT("{"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Key);
		if (Open == INDEX_NONE)
		{
			return;
		}
		int32 Depth = 0, Close = INDEX_NONE;
		for (int32 K = Open; K < Text.Len(); ++K)
		{
			const TCHAR C = Text[K];
			Depth += C == TEXT('{') ? 1 : C == TEXT('}') ? -1 : 0;
			if (Depth == 0)
			{
				Close = K;
				break;
			}
		}
		TSharedPtr<FJsonObject> Tally;
		if (Close == INDEX_NONE || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text.Mid(Open, Close - Open + 1)), Tally) || !Tally.IsValid())
		{
			return;
		}
		FAirTallySide& Side = Shape.Kills;
		Tally->TryGetStringField(TEXT("habit"), Side.Habit);
		Side.Scale = U * Fit;
		// (a slot as the file gives it, [x, y, z, nx, ny, nz]: the file has x forward and y to the right, the shape its
		// nose toward -X and its right hand at -Y; and its x, for how far aft it is)
		auto TakeSlot = [U, &Middle, Fit](const TSharedPtr<FJsonValue>& Slot, FVector& At, FVector& Out, double& X)
		{
			const TArray<TSharedPtr<FJsonValue>>* Six = nullptr;
			if (!Slot.IsValid() || !Slot->TryGetArray(Six) || Six->Num() < 6)
			{
				return false;
			}
			auto Of = [Six](int32 K) { return (*Six)[K]->AsNumber(); };
			At = (FVector(-Of(0), -Of(1), Of(2)) * U - Middle) * Fit;
			Out = FVector(-Of(3), -Of(4), Of(5)).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
			X = Of(0);
			return true;
		};
		// The paint under a point: the colour with the most of her skin about it, each of her triangles that faces the
		// same way and comes within 2 cm counting for its area, less the farther it lies. Her skin is a few large
		// triangles and her rivets and seams many small points, so the nearest point alone was a rivet's or a seam's
		// under a third of the slots (the 16 fighters of 22 November: 0 of 748 off her skin this way). Where none is
		// that close, the nearest point that faces the same way (not a stripe's edge on the other side of a seam).
		// The vote is by the file's paint of each point where the file gives them (the points the shape was made from,
		// in order), and the paint that wins is read at its own colour: a point of it with neither a mottle's soft blend
		// nor soot, the colour most such points have. So a name lying partly on a sprayed mottle (the C.202's smoke
		// rings) takes her base coat's ink, as the modeller's ACES.md and pictures do.
		const std::string FileText(TCHAR_TO_UTF8(*Text));
		const std::vector<int> FilePaints = AirScrew::NearPaints(FileText);
		const std::vector<int> FileBlends = NearNumbers(FileText, "blend");
		const std::vector<int> FileSoot = NearNumbers(FileText, "soot");
		const int32 Painted = FMath::Min(static_cast<int32>(FilePaints.size()), Shape.Colors.Num());
		TMap<int32, FColor> PlainOf;
		{
			TMap<int32, TMap<uint32, int32>> Seen;
			for (int32 P = 0; P < Painted; ++P)
			{
				const bool bBlended = P < static_cast<int32>(FileBlends.size()) && FileBlends[static_cast<size_t>(P)] > 0;
				const bool bSooted = P < static_cast<int32>(FileSoot.size()) && FileSoot[static_cast<size_t>(P)] > 0;
				if (!bBlended && !bSooted)
				{
					FColor Plain = Shape.Colors[P];
					Plain.A = 255;
					++Seen.FindOrAdd(FilePaints[static_cast<size_t>(P)]).FindOrAdd(Plain.ToPackedARGB());
				}
			}
			for (const TPair<int32, TMap<uint32, int32>>& Each : Seen)
			{
				int32 Commonest = 0;
				for (const TPair<uint32, int32>& Shade : Each.Value)
				{
					if (Shade.Value > Commonest)
					{
						Commonest = Shade.Value;
						PlainOf.Add(Each.Key, FColor(Shade.Key));
					}
				}
			}
		}
		const double SkinReach = 0.02 * U * Fit;
		auto PaintUnder = [&Shape, SkinReach, &FilePaints, Painted, &PlainOf](const FVector& At, const FVector& Out)
		{
			const int32 Known = FMath::Min3(Shape.Points.Num(), Shape.Colors.Num(), Shape.Normals.Num());
			TMap<uint32, double> Votes;
			TMap<int32, double> PaintVotes;
			for (int32 T = 0; T + 2 < Shape.Triangles.Num(); T += 3)
			{
				const int32 I0 = Shape.Triangles[T], I1 = Shape.Triangles[T + 1], I2 = Shape.Triangles[T + 2];
				if (I0 < 0 || I1 < 0 || I2 < 0 || I0 >= Known || I1 >= Known || I2 >= Known)
				{
					continue;
				}
				const FVector& A = Shape.Points[I0];
				const FVector& B = Shape.Points[I1];
				const FVector& C = Shape.Points[I2];
				// (a quick look first: within reach of the triangle's box)
				if (At.X < FMath::Min3(A.X, B.X, C.X) - SkinReach || At.X > FMath::Max3(A.X, B.X, C.X) + SkinReach
					|| At.Y < FMath::Min3(A.Y, B.Y, C.Y) - SkinReach || At.Y > FMath::Max3(A.Y, B.Y, C.Y) + SkinReach
					|| At.Z < FMath::Min3(A.Z, B.Z, C.Z) - SkinReach || At.Z > FMath::Max3(A.Z, B.Z, C.Z) + SkinReach)
				{
					continue;
				}
				// (its facing from its points' own, whichever way round its corners run)
				if (FVector::DotProduct((Shape.Normals[I0] + Shape.Normals[I1] + Shape.Normals[I2]).GetSafeNormal(), Out) < 0.5)
				{
					continue;
				}
				const double Away = FVector::Dist(FMath::ClosestPointOnTriangleToPoint(At, A, B, C), At);
				if (Away > SkinReach)
				{
					continue;
				}
				const double Weight = FVector::CrossProduct(B - A, C - A).Size() / 6.0 * FMath::Square(1.0 - Away / SkinReach);
				for (const int32 I : { I0, I1, I2 })
				{
					FColor Paint = Shape.Colors[I];
					Paint.A = 255;
					Votes.FindOrAdd(Paint.ToPackedARGB()) += Weight;
					if (I < Painted)
					{
						PaintVotes.FindOrAdd(FilePaints[static_cast<size_t>(I)]) += Weight;
					}
				}
			}
			int32 Won = INDEX_NONE;
			double WonBy = 0.0;
			for (const TPair<int32, double>& Vote : PaintVotes)
			{
				if (Vote.Value > WonBy)
				{
					WonBy = Vote.Value;
					Won = Vote.Key;
				}
			}
			if (const FColor* Plain = Won == INDEX_NONE ? nullptr : PlainOf.Find(Won))
			{
				return *Plain;
			}
			FColor Under(96, 96, 96, 255);
			double Most = 0.0;
			for (const TPair<uint32, double>& Vote : Votes)
			{
				if (Vote.Value > Most)
				{
					Most = Vote.Value;
					Under = FColor(Vote.Key);
				}
			}
			if (Most <= 0.0)
			{
				double Best = TNumericLimits<double>::Max();
				for (int32 P = 0; P < Known; ++P)
				{
					if (FVector::DotProduct(Shape.Normals[P], Out) < 0.5)
					{
						continue;
					}
					const double D = FVector::DistSquared(Shape.Points[P], At);
					if (D < Best)
					{
						Best = D;
						Under = Shape.Colors[P];
					}
				}
			}
			Under.A = 255;
			return Under;
		};
		// His name's line (the modeller's tally.name: ACES.md), and the paint under its middle for its ink.
		const TSharedPtr<FJsonObject>* NameAt = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* Points = nullptr;
		if (Tally->TryGetObjectField(TEXT("name"), NameAt) && (*NameAt)->TryGetArrayField(TEXT("line"), Points) && Points->Num() >= 2)
		{
			double Front = 0.0;
			for (const TSharedPtr<FJsonValue>& Point : *Points)
			{
				FVector At, Out;
				double X = 0.0;
				if (!TakeSlot(Point, At, Out, X))
				{
					continue;
				}
				if (Side.Line.Num() == 0)
				{
					Front = X;
				}
				Side.Line.Add(At);
				Side.LineOut.Add(Out);
				Side.LineAft.Add(Front - X);
			}
			Side.Cap = (*NameAt)->HasField(TEXT("cap")) ? (*NameAt)->GetNumberField(TEXT("cap")) : 0.05;
			Side.CapMin = (*NameAt)->HasField(TEXT("cap_min")) ? (*NameAt)->GetNumberField(TEXT("cap_min")) : 0.035;
			Side.Long = (*NameAt)->HasField(TEXT("long")) ? (*NameAt)->GetNumberField(TEXT("long")) : (Side.LineAft.Num() > 0 ? Side.LineAft.Last() : 0.0);
			if (Side.Line.Num() >= 2)
			{
				const int32 Mid = Side.Line.Num() / 2;
				Side.NameSkin = PaintUnder(Side.Line[Mid], Side.LineOut[Mid]);
			}
			else
			{
				Side.Line.Reset();
				Side.LineOut.Reset();
				Side.LineAft.Reset();
			}
		}
		// The rudder's bars (Germany's habit: tally.rudder, a white bar a kill; the scene's rudders do not turn).
		const TSharedPtr<FJsonObject>* RudderAt = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* BarSlots = nullptr;
		if (Tally->TryGetObjectField(TEXT("rudder"), RudderAt) && (*RudderAt)->TryGetArrayField(TEXT("slots"), BarSlots))
		{
			Side.BarRadius = ((*RudderAt)->HasField(TEXT("radius")) ? (*RudderAt)->GetNumberField(TEXT("radius")) : 0.045) * U * Fit;
			for (const TSharedPtr<FJsonValue>& Slot : *BarSlots)
			{
				FVector At, Out;
				double X = 0.0;
				if (TakeSlot(Slot, At, Out, X))
				{
					Side.Bars.Add(At);
					Side.BarsOut.Add(Out);
					Side.BarsSkin.Add(PaintUnder(At, Out));
				}
			}
		}
		const TSharedPtr<FJsonObject>* KillsAt = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* Slots = nullptr;
		if (!Tally->TryGetObjectField(TEXT("kills"), KillsAt) || !(*KillsAt)->TryGetArrayField(TEXT("slots"), Slots))
		{
			return;
		}
		Side.Radius = (*KillsAt)->HasField(TEXT("radius")) ? (*KillsAt)->GetNumberField(TEXT("radius")) * U * Fit : 0.045 * U * Fit;
		if ((*KillsAt)->HasField(TEXT("per_row")))
		{
			Side.PerRow = FMath::Clamp(static_cast<int32>((*KillsAt)->GetNumberField(TEXT("per_row"))), 1, 20);
		}
		for (const TSharedPtr<FJsonValue>& Slot : *Slots)
		{
			FVector At, Out;
			double X = 0.0;
			if (TakeSlot(Slot, At, Out, X))
			{
				Side.At.Add(At);
				Side.Out.Add(Out);
			}
		}
		// (the painter's hand, where the file gives one: kills.hand, or the tally's hand.kills)
		const TArray<TSharedPtr<FJsonValue>>* Hand = nullptr;
		const TSharedPtr<FJsonObject>* Hands = nullptr;
		if (!(*KillsAt)->TryGetArrayField(TEXT("hand"), Hand) && Tally->TryGetObjectField(TEXT("hand"), Hands))
		{
			(*Hands)->TryGetArrayField(TEXT("kills"), Hand);
		}
		if (Hand)
		{
			for (const TSharedPtr<FJsonValue>& One : *Hand)
			{
				const TArray<TSharedPtr<FJsonValue>>* Four = nullptr;
				if (One.IsValid() && One->TryGetArray(Four) && Four->Num() >= 4)
				{
					Side.Hand.Add(FVector4((*Four)[0]->AsNumber(), (*Four)[1]->AsNumber(), (*Four)[2]->AsNumber() * U * Fit, (*Four)[3]->AsNumber() * U * Fit));
				}
			}
		}
		// The paint under each slot, and the panel's lightness from them all (the sheet's light set at L* 50 or more).
		double Sum[3] = { 0.0, 0.0, 0.0 };
		for (int32 K = 0; K < Side.At.Num(); ++K)
		{
			const FColor Under = PaintUnder(Side.At[K], Side.Out[K]);
			Side.Skin.Add(Under);
			const FLinearColor Lin(Under);
			Sum[0] += Lin.R;
			Sum[1] += Lin.G;
			Sum[2] += Lin.B;
		}
		if (Side.At.Num() > 0)
		{
			const double Y = (0.2126 * Sum[0] + 0.7152 * Sum[1] + 0.0722 * Sum[2]) / Side.At.Num();
			const double L = Y > 216.0 / 24389.0 ? 116.0 * FMath::Pow(Y, 1.0 / 3.0) - 16.0 : 24389.0 / 27.0 * Y;
			Side.bLight = L >= 50.0;
		}
	}

	/**
	 * (the row "flyGlass", Battle/AirGlass.h) A near shape's panes lifted out of it into a piece of their own, and the walls
	 * about them laid again facing in, in the file's cockpit paint, and her men put right side out: last of all, once its airscrews and its bay are out. A
	 * file whose glass has nobody behind it, or whose points are not the shape's, is left as it was. True when opened.
	 */
	static bool TakePanes(FShape& Shape, const FMiniatureMesh& Made, const FString& Kind, const FVector& Middle, double Fit, double U)
	{
		if (Kind.StartsWith(TEXT("Hull/")))
		{
			return false; // (the row "flyB17New": her glass is in meshes of her own, AirBattleHull.inl)
		}
		if (!Shape.Skin.IsEmpty())
		{
			return false; // (and so is any other painted aircraft's, AirBattleSkins.inl)
		}
		const std::shared_ptr<const std::string> Held = !(Fit > 0.0) || Shape.Points.Num() != Made.Vertices.Num() || Shape.Normals.Num() != Shape.Points.Num() || Shape.Colors.Num() != Shape.Points.Num()
			? nullptr : ModelFileText(FPaths::ProjectContentDir() / TEXT("Models") / (Kind + TEXT(".json")));
		if (!Held)
		{
			return false;
		}
		const std::string& FileText = *Held;
		const std::vector<int> FilePaints = AirScrew::NearPaints(FileText);
		if (FilePaints.empty() || static_cast<int32>(FilePaints.size()) > Shape.Points.Num())
		{
			return false;
		}
		const AirGlass::Paints Are = AirGlass::PaintsOf(FileText);
		std::vector<double> At, Out;
		At.reserve(static_cast<size_t>(Shape.Points.Num()) * 3);
		Out.reserve(static_cast<size_t>(Shape.Points.Num()) * 3);
		for (int32 K = 0; K < Shape.Points.Num(); ++K)
		{
			const FVector Place = Shape.Points[K] / (U * Fit) + Middle / U; // (in the file's own metres, as ShapeOf took them)
			At.insert(At.end(), { Place.X, Place.Y, Place.Z });
			Out.insert(Out.end(), { Shape.Normals[K].X, Shape.Normals[K].Y, Shape.Normals[K].Z });
		}
		const std::vector<int> Corners(Shape.Triangles.GetData(), Shape.Triangles.GetData() + Shape.Triangles.Num());
		const AirGlass::Opened Found = AirGlass::Open(Are, FilePaints, At, Out, Corners);
		if (!Found.bOpen)
		{
			return false;
		}
		// (her men's heads, helmets and boots right side out, before anybody sees them: AirGlass::Opened::Turned)
		for (const int Triangle : Found.Turned)
		{
			const int32 Second = Shape.Triangles[Triangle * 3 + 1];
			Shape.Triangles[Triangle * 3 + 1] = Shape.Triangles[Triangle * 3 + 2];
			Shape.Triangles[Triangle * 3 + 2] = Second;
		}
		for (const int Point : Found.TurnedPoints)
		{
			Shape.Normals[Point] = -Shape.Normals[Point];
		}
		// (the glasses of their goggles clear of their cups, and smoked, or they read as a bullet's hole: AirGlass::LensLiftM)
		for (const int Point : Found.Lenses)
		{
			Shape.Points[Point] += Shape.Normals[Point] * (AirGlass::LensLiftM * U * Fit);
			FColor& Smoked = Shape.Colors[Point];
			Smoked.R = static_cast<uint8>(Smoked.R * AirGlass::LensKept);
			Smoked.G = static_cast<uint8>(Smoked.G * AirGlass::LensKept);
			Smoked.B = static_cast<uint8>(Smoked.B * AirGlass::LensKept);
		}
		const double Inset = AirGlass::LiningInsetM * U * Fit;
		auto Lift = [&Shape, Inset](const std::vector<int>& Which, FShape::FPiece& Into, bool bInward, const FColor& Within)
		{
			TMap<int32, int32> Remap;
			for (const int Triangle : Which)
			{
				int32 Three[3] = { 0, 0, 0 };
				for (int32 C = 0; C < 3; ++C)
				{
					const int32 Corner = Shape.Triangles[Triangle * 3 + C];
					const int32* Was = Remap.Find(Corner);
					if (!Was)
					{
						Was = &Remap.Add(Corner, Into.Points.Num());
						Into.Points.Add(bInward ? Shape.Points[Corner] - Shape.Normals[Corner] * Inset : Shape.Points[Corner]);
						Into.Normals.Add(bInward ? -Shape.Normals[Corner] : Shape.Normals[Corner]);
						Into.Colors.Add(bInward ? Within : Shape.Colors[Corner]);
						Into.From.Add(Corner);
					}
					Three[C] = *Was;
				}
				if (bInward)
				{
					Into.Triangles.Append({ Three[0], Three[2], Three[1] });
				}
				else
				{
					Into.Triangles.Append({ Three[0], Three[1], Three[2] });
				}
			}
		};
		Lift(Found.Panes, Shape.Panes, false, FColor::White);
		Lift(Found.Lining, Shape.Lining, true, FColor(Are.Lining[0], Are.Lining[1], Are.Lining[2], 255));
		TArray<int32> Kept;
		Kept.Reserve(Shape.Triangles.Num());
		size_t Next = 0;
		for (int32 T = 0; T + 2 < Shape.Triangles.Num(); T += 3)
		{
			if (Next < Found.Panes.size() && Found.Panes[Next] == T / 3)
			{
				++Next;
				continue;
			}
			Kept.Append({ Shape.Triangles[T], Shape.Triangles[T + 1], Shape.Triangles[T + 2] });
		}
		Shape.Triangles = MoveTemp(Kept);
		return true;
	}

	/** (Store, the row "flyBombLook": with no doors to open, the part of this name, slung under her, is lifted out as the
	 * racked load is, to be hung as the real one and to go when it falls; null, as before, only a bay is) */
	static void TakeBay(FShape& Shape, const FMiniatureMesh& Made, const FString& Kind, const FVector& Middle, double Fit, double U, const TCHAR* Store = nullptr)
	{
		// (Waste, 25 December 2026: the two fields of her file that are asked for, BayOf; with tc.Speed.AirFileOnce on
		// found in its text, no longer the whole file built into a tree for them)
		TSharedPtr<FJsonObject> File;
		const TArray<TSharedPtr<FJsonValue>>* Parts = nullptr;
		TArray<int32> PartOfPoint;
		if (!BayOf(Kind, File, Parts, PartOfPoint)
			|| PartOfPoint.Num() == 0 || PartOfPoint.Num() > Made.Vertices.Num() || Shape.Points.Num() != Made.Vertices.Num())
		{
			return;
		}
		// (the file has x forward and y to the right; the shape the nose toward -X, the right hand at -Y, a metre U, about Middle, Fit)
		auto Place = [&](const TArray<TSharedPtr<FJsonValue>>& Xyz) { return (FVector(-Xyz[0]->AsNumber(), -Xyz[1]->AsNumber(), Xyz[2]->AsNumber()) * U - Middle) * Fit; };
		TMap<int32, int32> PieceOfPart; // the file's part: 0 and 1 the doors, 2 the racked load
		TArray<FShape::FPiece> Pieces;
		Pieces.SetNum(3);
		int32 DoorsFound = 0;
		for (int32 K = 0; K < Parts->Num(); ++K)
		{
			const TSharedPtr<FJsonObject> Part = (*Parts)[K]->AsObject();
			FString Name, PartKind;
			if (!Part.IsValid() || !Part->TryGetStringField(TEXT("name"), Name))
			{
				continue;
			}
			Part->TryGetStringField(TEXT("kind"), PartKind);
			const TArray<TSharedPtr<FJsonValue>> *Pivot = nullptr, *Axis = nullptr, *Limits = nullptr;
			if ((Name == TEXT("bay.port") || Name == TEXT("bay.starboard")) && PartKind == TEXT("turn") && DoorsFound < 2
				&& Part->TryGetArrayField(TEXT("pivot"), Pivot) && Pivot->Num() == 3 && Part->TryGetArrayField(TEXT("axis"), Axis) && Axis->Num() == 3)
			{
				FShape::FPiece& Door = Pieces[DoorsFound];
				Door.Pivot = Place(*Pivot);
				Door.Axis = FVector(-(*Axis)[0]->AsNumber(), -(*Axis)[1]->AsNumber(), (*Axis)[2]->AsNumber()).GetSafeNormal();
				if (Part->TryGetArrayField(TEXT("limits"), Limits) && Limits->Num() == 2)
				{
					Door.Most = FMath::Clamp((*Limits)[1]->AsNumber(), 0.0, 120.0);
				}
				PieceOfPart.Add(K, DoorsFound++);
			}
			else if (Name == TEXT("bombs") || (Store && Name == Store))
			{
				PieceOfPart.Add(K, 2);
			}
		}
		if (DoorsFound != 2 && !(Store && DoorsFound == 0))
		{
			return;
		}
		TArray<TMap<int32, int32>> Remap;
		Remap.SetNum(3);
		TArray<int32> Kept;
		Kept.Reserve(Shape.Triangles.Num());
		for (int32 T = 0; T + 2 < Shape.Triangles.Num(); T += 3)
		{
			const int32 A = Shape.Triangles[T];
			const int32 First = A < PartOfPoint.Num() ? PartOfPoint[A] : 0;
			const int32* Piece = PieceOfPart.Find(First);
			bool bOne = Piece != nullptr;
			for (int32 C = 1; C < 3 && bOne; ++C)
			{
				const int32 Corner = Shape.Triangles[T + C];
				bOne = (Corner < PartOfPoint.Num() ? PartOfPoint[Corner] : 0) == First;
			}
			if (!bOne)
			{
				Kept.Append({ Shape.Triangles[T], Shape.Triangles[T + 1], Shape.Triangles[T + 2] });
				continue;
			}
			FShape::FPiece& Into = Pieces[*Piece];
			for (int32 C = 0; C < 3; ++C)
			{
				const int32 Corner = Shape.Triangles[T + C];
				int32* Was = Remap[*Piece].Find(Corner);
				if (!Was)
				{
					Was = &Remap[*Piece].Add(Corner, Into.Points.Num());
					Into.Points.Add(Shape.Points[Corner]);
					Into.Normals.Add(Shape.Normals.IsValidIndex(Corner) ? Shape.Normals[Corner] : FVector::UpVector);
					Into.Colors.Add(Shape.Colors.IsValidIndex(Corner) ? Shape.Colors[Corner] : FColor::White);
					// (her own finish with them, the rows flyB17Sheen and flyMustangMetal: none for every other shape)
					if (Shape.Sheen.Num() == Shape.Points.Num())
					{
						Into.Sheen.Add(Shape.Sheen[Corner]);
					}
				}
				Into.Triangles.Add(*Was);
			}
		}
		if (Pieces[0].Triangles.Num() == 0 || Pieces[1].Triangles.Num() == 0)
		{
			// (the row "flyBombLook": no doors, or a torpedo's, whose doors her file leaves out: the store under her, where
			// it is one store and not a row of rockets along her wings)
			if (Store && Pieces[0].Triangles.Num() == 0 && Pieces[1].Triangles.Num() == 0 && Pieces[2].Triangles.Num() > 0)
			{
				const FVector Slung = FBox(Pieces[2].Points).GetSize() / U;
				if (AirBombs::OneStore(Slung.X, Slung.Y))
				{
					Shape.Triangles = MoveTemp(Kept);
					Shape.Racked = MoveTemp(Pieces[2]);
				}
			}
			return;
		}
		Shape.Triangles = MoveTemp(Kept);
		Shape.Doors = { MoveTemp(Pieces[0]), MoveTemp(Pieces[1]) };
		Shape.Racked = MoveTemp(Pieces[2]);
	}

	/**
	 * (the row "flyGunsTurn", Battle/AirTurret.h) A near shape's turrets and hand guns lifted out of it, a piece a mount, to
	 * turn: last of all, once its airscrews, its bay and its panes are out. The lining of a turret's own walls goes into its
	 * piece (the same ink); its panes stay with the panes, and which they are is kept, to turn with it.
	 */
	static void TakeGuns(FShape& Shape, const FMiniatureMesh& Made, const FString& Kind, const FVector& Middle, double Fit, double U)
	{
		const std::shared_ptr<const std::string> Held = !(Fit > 0.0) || Shape.Points.Num() != Made.Vertices.Num() || Shape.Normals.Num() != Shape.Points.Num() || Shape.Colors.Num() != Shape.Points.Num()
			? nullptr : ModelFileText(FPaths::ProjectContentDir() / TEXT("Models") / (Kind + TEXT(".json")));
		if (!Held)
		{
			return;
		}
		AirTurret::File Law = AirTurret::Read(*Held);
		if (Law.Mounts.empty() || static_cast<int32>(Law.Part.size()) > Shape.Points.Num())
		{
			return;
		}
		std::vector<AirTurret::Vec> At;
		At.reserve(static_cast<size_t>(Shape.Points.Num()));
		for (int32 K = 0; K < Shape.Points.Num(); ++K)
		{
			const FVector Place = Middle / U + Shape.Points[K] / (U * Fit); // (in metres, the nose toward -X, the right hand at -Y)
			At.push_back(AirTurret::Vec(-Place.X, -Place.Y, Place.Z));
		}
		// (her travel by her whole skin, whatever has been lifted out of it: the same with every other row on or off)
		AirTurret::Clear(Law, At, std::vector<int>(Made.Triangles.GetData(), Made.Triangles.GetData() + Made.Triangles.Num()));
		const int32 Many = static_cast<int32>(Law.Mounts.size());
		const std::vector<int> Whose = AirTurret::Whose(Law, std::vector<int>(Shape.Triangles.GetData(), Shape.Triangles.GetData() + Shape.Triangles.Num()));
		std::vector<int> LiningWas;
		for (const int32 Corner : Shape.Lining.Triangles)
		{
			LiningWas.push_back(Shape.Lining.From[Corner]);
		}
		const std::vector<int> LiningOf = AirTurret::Whose(Law, LiningWas);
		Shape.Guns.SetNum(Many);
		Shape.GunsFrom.Init(0, Many);
		// (into its piece from From, a triangle at a time, each of its points once: Remap by the point it was)
		auto Lift = [](const TArray<int32>& Corners, int32 T, const TArray<FVector>& Points, const TArray<FVector>& Normals, const TArray<FColor>& Colors, const TArray<FVector2D>& Sheen,
			FShape::FPiece& Into, TMap<int32, int32>& Remap, bool bSheen)
		{
			for (int32 C = 0; C < 3; ++C)
			{
				const int32 Corner = Corners[T * 3 + C];
				const int32* Was = Remap.Find(Corner);
				if (!Was)
				{
					Was = &Remap.Add(Corner, Into.Points.Num());
					Into.Points.Add(Points[Corner]);
					Into.Normals.Add(Normals[Corner]);
					Into.Colors.Add(Colors[Corner]);
					if (bSheen)
					{
						Into.Sheen.Add(Sheen.Num() == Points.Num() ? Sheen[Corner] : FVector2D(0.0, 0.0));
					}
				}
				Into.Triangles.Add(*Was);
			}
		};
		const bool bSheen = Shape.Sheen.Num() == Shape.Points.Num();
		for (int32 M = 0; M < Many; ++M)
		{
			FShape::FPiece& Into = Shape.Guns[M];
			// (what only trains first, then what lifts too)
			for (int32 Half = 0; Half < 2; ++Half)
			{
				if (Half == 1)
				{
					Shape.GunsFrom[M] = Into.Points.Num();
				}
				TMap<int32, int32> Remap, LiningRemap;
				for (int32 T = 0; T < static_cast<int32>(Whose.size()); ++T)
				{
					if (Whose[T] == M * 2 + Half)
					{
						Lift(Shape.Triangles, T, Shape.Points, Shape.Normals, Shape.Colors, Shape.Sheen, Into, Remap, bSheen);
					}
				}
				for (int32 T = 0; T < static_cast<int32>(LiningOf.size()); ++T)
				{
					if (LiningOf[T] == M * 2 + Half)
					{
						Lift(Shape.Lining.Triangles, T, Shape.Lining.Points, Shape.Lining.Normals, Shape.Lining.Colors, Shape.Lining.Sheen, Into, LiningRemap, bSheen);
					}
				}
			}
			const AirTurret::Vec& Pivot = Law.Mounts[M].Pivot;
			Into.Pivot = (FVector(-Pivot.X, -Pivot.Y, Pivot.Z) * U - Middle) * Fit;
		}
		auto Leave = [](TArray<int32>& Corners, const std::vector<int>& Taken)
		{
			TArray<int32> Kept;
			Kept.Reserve(Corners.Num());
			for (int32 T = 0; T + 2 < Corners.Num(); T += 3)
			{
				if (Taken[T / 3] < 0)
				{
					Kept.Append({ Corners[T], Corners[T + 1], Corners[T + 2] });
				}
			}
			Corners = MoveTemp(Kept);
		};
		Leave(Shape.Triangles, Whose);
		Leave(Shape.Lining.Triangles, LiningOf);
		for (int32 Point = 0; Point < Shape.Panes.From.Num(); ++Point)
		{
			const int32 Corner = Shape.Panes.From[Point];
			const int32 Part = Corner < static_cast<int32>(Law.Part.size()) ? Law.Part[Corner] : -1;
			for (int32 M = 0; M < Many && Part >= 0; ++M)
			{
				if (Part == Law.Mounts[M].Base || Part == Law.Mounts[M].Guns)
				{
					FShape::FGunPane Pane;
					Pane.Point = Point;
					Pane.Mount = M;
					Pane.bLifts = Part == Law.Mounts[M].Guns;
					Shape.GunPanes.Add(Pane);
				}
			}
		}
		Law.Part.clear(); // (done with: each piece knows its own points)
		Shape.GunLaw = MoveTemp(Law);
	}

	/** A mount's turning in the shape's frame (its nose toward -X, its right hand at -Y: the file's, half round about the
	 * upright, so each angle keeps its sense): what only trains, and what lifts and trains. */
	static void GunTurns(const AirTurret::Mount& Mount, const AirTurret::Angles& Stand, FQuat& Train, FQuat& Whole)
	{
		const FVector About(-Mount.TrainAxis.X, -Mount.TrainAxis.Y, Mount.TrainAxis.Z), Across(-Mount.LiftAxis.X, -Mount.LiftAxis.Y, Mount.LiftAxis.Z);
		Train = FQuat(About, FMath::DegreesToRadians(Stand.Train));
		Whole = Train * FQuat(Across, FMath::DegreesToRadians(Stand.Lift));
	}

	/** The row "flyBombLook": a load as the real bombs hang in or under an aircraft (Battle/AirBombRacks.h), in her shape's
	 * frame and units, for her mesh's section 4; kept by her shape, the bomb's kind and how many. */
	struct FHung
	{
		AirBombs::HungLoad Load;
		TArray<FVector> Points, Normals;
		TArray<int32> Triangles;
		TArray<FColor> Colors;
	};

	static TMap<FString, FHung>& Hungs()
	{
		static TMap<FString, FHung> Kept;
		return Kept;
	}

	/** Count bombs of the kind Sort hung as she carried them: in her bay, by its doors and her file's own load, or slung
	 * where her file's own store is. Without a point where they cannot be (her file's own is drawn then). */
	static FHung HangLoad(const FShape& Shape, int32 Sort, int32 Count, bool bNoseUp, double U)
	{
		FHung Out;
		const std::vector<AirBombs::Kind>& Every = AirBombs::Kinds();
		if (Sort < 0 || Sort >= static_cast<int32>(Every.size()) || Count < 1 || Shape.Racked.Points.Num() == 0)
		{
			return Out;
		}
		const AirBombs::Kind& Real = Every[Sort];
		// (the shape has her nose toward -X and her right hand at -Y; the racks' law X forward, Y to the right, metres)
		AirBombs::Skin Hull;
		Hull.Points.reserve(static_cast<size_t>(Shape.Points.Num()) * 3);
		for (const FVector& Each : Shape.Points)
		{
			Hull.Points.push_back(-Each.X / U);
			Hull.Points.push_back(-Each.Y / U);
			Hull.Points.push_back(Each.Z / U);
		}
		Hull.Triangles.assign(Shape.Triangles.GetData(), Shape.Triangles.GetData() + Shape.Triangles.Num());
		std::vector<AirBombs::Station> Stations;
		if (Shape.Doors.Num() == 2)
		{
			const FBox Own(Shape.Racked.Points);
			FBox Shut(Shape.Doors[0].Points);
			Shut += FBox(Shape.Doors[1].Points);
			AirBombs::Room Bay;
			Bay.LoadLo = { -Own.Max.X / U, -Own.Max.Y / U, Own.Min.Z / U };
			Bay.LoadHi = { -Own.Min.X / U, -Own.Min.Y / U, Own.Max.Z / U };
			Bay.DoorLo = { -Shut.Max.X / U, -Shut.Max.Y / U, Shut.Min.Z / U };
			Bay.DoorHi = { -Shut.Min.X / U, -Shut.Min.Y / U, Shut.Max.Z / U };
			Stations = AirBombs::HangInBay(Real.Is, Count, bNoseUp, Bay, Hull);
		}
		else
		{
			std::vector<double> Own;
			Own.reserve(static_cast<size_t>(Shape.Racked.Points.Num()) * 3);
			for (const FVector& Each : Shape.Racked.Points)
			{
				Own.push_back(-Each.X / U);
				Own.push_back(-Each.Y / U);
				Own.push_back(Each.Z / U);
			}
			Stations = AirBombs::HangOutside(Real, Count, Own, Hull);
		}
		Out.Load = AirBombs::HangUp(Real, Stations);
		const AirBombs::Shape& From = Out.Load.Is;
		FMiniatureMesh Laid;
		const int32 Many = From.Count();
		for (int32 Point = 0; Point < Many; ++Point)
		{
			Laid.Add(FVector(-From.Points[3 * Point], -From.Points[3 * Point + 1], From.Points[3 * Point + 2]) * U,
				FVector(-From.Facings[3 * Point], -From.Facings[3 * Point + 1], From.Facings[3 * Point + 2]),
				FColor(From.Paints[Point].R, From.Paints[Point].G, From.Paints[Point].B, 255));
		}
		const int32 Corners = static_cast<int32>(From.Triangles.size());
		for (int32 Corner = 0; Corner + 2 < Corners; Corner += 3)
		{
			const int32 A = From.Triangles[Corner], B = From.Triangles[Corner + 1], C = From.Triangles[Corner + 2];
			Laid.Face(A, B, C, Laid.Normals[A] + Laid.Normals[B] + Laid.Normals[C]);
		}
		Out.Points = Laid.Vertices;
		Out.Normals = Laid.Normals;
		Out.Triangles = Laid.Triangles;
		Out.Colors = Laid.Colors;
		return Out;
	}

	/** The load's points with Away of its bombs let go: theirs drawn in to one point, so that nothing of them is drawn. */
	static TArray<FVector> HungLeft(const FHung& Hung, int32 Away)
	{
		TArray<FVector> Points = Hung.Points;
		const int32 Gone = FMath::Min(static_cast<int32>(AirBombs::PointsGone(Hung.Load, Away)), Points.Num());
		for (int32 K = 1; K < Gone; ++K)
		{
			Points[K] = Points[0];
		}
		return Points;
	}

	/** A bay door turned Degrees about its hinge (plus opens): its points and facings, for the mesh's section. */
	static void TurnDoor(const FShape::FPiece& Door, double Degrees, TArray<FVector>& Points, TArray<FVector>& Normals)
	{
		const FQuat Turn(Door.Axis, FMath::DegreesToRadians(Degrees));
		Points.SetNum(Door.Points.Num());
		Normals.SetNum(Door.Normals.Num());
		for (int32 K = 0; K < Door.Points.Num(); ++K)
		{
			Points[K] = Door.Pivot + Turn.RotateVector(Door.Points[K] - Door.Pivot);
		}
		for (int32 K = 0; K < Door.Normals.Num(); ++K)
		{
			Normals[K] = Turn.RotateVector(Door.Normals[K]);
		}
	}

	/**
	 * An airscrew turning, as a film's camera sees it: a see-through dark disc in its own Y-Z plane (the shaft along X),
	 * clear at the boss and soft at the tips, darker where each blade sweeps, so that it is seen to turn. Both faces.
	 */
	static void LayDisc(const AirScrew::DiscMade& Made, const FVector& At, TArray<FVector>& Points, TArray<int32>& Triangles, TArray<FVector>& Normals, TArray<FColor>& Colours)
	{
		const int32 First = Points.Num();
		for (size_t K = 0; K < Made.Points.size(); ++K)
		{
			Points.Add(At + FVector(Made.Points[K].X, Made.Points[K].Y, Made.Points[K].Z));
			Normals.Add(FVector(1.0, 0.0, 0.0));
			Colours.Add(FColor(Made.Red[K], Made.Green[K], Made.Blue[K], Made.Alpha[K]));
		}
		for (const int T : Made.Triangles)
		{
			Triangles.Add(First + T);
		}
	}

	/** (bSmear, the row "flyPropSpin": the stronger trailing smear of Battle/AirScrew's MakeDisc, as many triangles) */
	static void DiscOf(double Radius, int32 Blades, TArray<FVector>& Points, TArray<int32>& Triangles, TArray<FVector>& Normals, TArray<FColor>& Colours, bool bSmear = false)
	{
		if (bSmear)
		{
			LayDisc(AirScrew::MakeDisc(Radius, Blades, false), FVector::ZeroVector, Points, Triangles, Normals, Colours);
			return;
		}
		constexpr int32 Round = 48;
		const double Rings[4] = { 0.12, 0.5, 0.9, 1.0 };
		for (int32 Ring = 0; Ring < 4; ++Ring)
		{
			for (int32 K = 0; K < Round; ++K)
			{
				const double A = UE_DOUBLE_TWO_PI * K / Round;
				// (the sweep of each blade: a dark smear behind it, fading round to the next)
				const double Swept = FMath::Pow(0.5 + 0.5 * FMath::Cos(Blades * A), 5.0);
				const double Alpha = Ring == 0 || Ring == 3 ? 0.0 : (Ring == 1 ? 46.0 + 80.0 * Swept : 34.0 + 64.0 * Swept);
				Points.Add(FVector(0.0, FMath::Sin(A), FMath::Cos(A)) * Radius * Rings[Ring]);
				Normals.Add(FVector(1.0, 0.0, 0.0));
				Colours.Add(FColor(30, 30, 32, static_cast<uint8>(FMath::Clamp(Alpha, 0.0, 255.0))));
			}
		}
		for (int32 Ring = 0; Ring < 3; ++Ring)
		{
			for (int32 K = 0; K < Round; ++K)
			{
				const int32 A = Ring * Round + K, B = Ring * Round + (K + 1) % Round, C = A + Round, D = B + Round;
				Triangles.Append({ A, B, D, A, D, C });
				Triangles.Append({ A, D, B, A, C, D });
			}
		}
	}

	/**
	 * An airscrew stopped, its blades feathered (turned edge on to the wind, so the dead engine is not dragged round):
	 * each blade a strip from the boss to the tip, its chord along the shaft, with a thin face across it so it reads from
	 * ahead as well as from the side. In the disc's frame (the shaft along X); both faces; near black.
	 */
	static void BladesOf(double Radius, int32 Blades, TArray<FVector>& Points, TArray<int32>& Triangles, TArray<FVector>& Normals, TArray<FColor>& Colours)
	{
		const double Steps[4] = { 0.12, 0.45, 0.8, 1.0 };
		const double Chords[4] = { 0.15, 0.16, 0.12, 0.07 };
		for (int32 Blade = 0; Blade < Blades; ++Blade)
		{
			const double A = UE_DOUBLE_TWO_PI * Blade / FMath::Max(1, Blades);
			const FVector Along(0.0, FMath::Sin(A), FMath::Cos(A));
			const FVector Across(0.0, FMath::Cos(A), -FMath::Sin(A));
			// (the chord along the shaft, then the thin face in the disc's plane)
			for (int32 Face = 0; Face < 2; ++Face)
			{
				const FVector Wide = Face == 0 ? FVector(1.0, 0.0, 0.0) : Across * 0.3;
				const FVector Facing = Face == 0 ? Across : FVector(1.0, 0.0, 0.0);
				const int32 First = Points.Num();
				for (int32 K = 0; K < 4; ++K)
				{
					for (int32 Side = 0; Side < 2; ++Side)
					{
						Points.Add(Along * Radius * Steps[K] + Wide * Radius * Chords[K] * (Side == 0 ? -0.5 : 0.5));
						Normals.Add(Facing);
						Colours.Add(FColor(38, 38, 40, 255));
					}
				}
				for (int32 K = 0; K < 3; ++K)
				{
					const int32 P0 = First + K * 2, P1 = P0 + 1, P2 = P0 + 2, P3 = P0 + 3;
					Triangles.Append({ P0, P1, P3, P0, P3, P2 });
					Triangles.Append({ P0, P3, P1, P0, P2, P3 });
				}
			}
		}
	}

	/** An airscrew standing still, about its hub: those blades, or (bFilm, the row "flyPropFilm") the same with their tips in
	 * their paint, as the finer B-17's are painted (Battle/AirLooks.h's MakeFeathered). */
	static void StoppedScrew(const FShape::FScrewAt& Screw, bool bFilm, TArray<FVector>& Points, TArray<int32>& Triangles, TArray<FVector>& Normals, TArray<FColor>& Colours)
	{
		if (!bFilm)
		{
			BladesOf(Screw.Radius, Screw.Blades, Points, Triangles, Normals, Colours);
			return;
		}
		const unsigned char Tip[3] = { Screw.Tip.R, Screw.Tip.G, Screw.Tip.B };
		const AirLooks::Coloured Feathered = AirLooks::MakeFeathered(Screw.Radius, Screw.Blades, Screw.Tip.A > 0 ? Tip : nullptr);
		for (int32 StillPoint = 0; StillPoint < Feathered.Count(); ++StillPoint)
		{
			const size_t StillFrom = static_cast<size_t>(StillPoint) * 3;
			Points.Add(FVector(Feathered.Points[StillFrom], Feathered.Points[StillFrom + 1], Feathered.Points[StillFrom + 2]));
			Normals.Add(FVector(Feathered.Normals[StillFrom], Feathered.Normals[StillFrom + 1], Feathered.Normals[StillFrom + 2]));
			Colours.Add(FColor(Feathered.Rgb[StillFrom], Feathered.Rgb[StillFrom + 1], Feathered.Rgb[StillFrom + 2], 255));
		}
		Triangles.Append(Feathered.Triangles.data(), static_cast<int32>(Feathered.Triangles.size()));
	}

	/**
	 * A stand-in's coat in the paint its navy flew (the art director's note on the first Mac run: three orange-yellow
	 * aircraft over Oahu, whose side could not be told). The plain machines wear their country's colour on the map; the
	 * carrier aircraft of 1941-42 wore the Japanese navy's grey, or the American navy's blue-grey. Every point whose
	 * colour is the coat's, or the coat's shaded, is painted the same shade of the new one; marks, glass, metal and the
	 * undersides keep theirs.
	 */
	static void Recoat(TArray<FColor>& Colors, const FColor& From, const FColor& To)
	{
		for (FColor& C : Colors)
		{
			const double R = C.R / FMath::Max(1.0, static_cast<double>(From.R));
			const double G = C.G / FMath::Max(1.0, static_cast<double>(From.G));
			const double B = C.B / FMath::Max(1.0, static_cast<double>(From.B));
			const double Mean = (R + G + B) / 3.0;
			if (Mean < 0.4 || Mean > 1.3 || FMath::Abs(R - Mean) > 0.07 || FMath::Abs(G - Mean) > 0.07 || FMath::Abs(B - Mean) > 0.07)
			{
				continue;
			}
			auto Shade = [Mean](uint8 Channel) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(Channel * Mean), 0, 255)); };
			C = FColor(Shade(To.R), Shade(To.G), Shade(To.B), C.A);
		}
	}

	/** The navy paint a stand-in wears, by its nation and model; false if it keeps its own. */
	static bool NavyCoat(const FString& Nation, const FString& Model, FColor& Out)
	{
		if (Nation == TEXT("JAP") || Nation == TEXT("JPN"))
		{
			Out = FColor::FromHex(TEXT("A9B19F")); // (the Japanese navy's grey, as the battle models' Zero, Kate and Val)
			return true;
		}
		// (the recordings name them either way: "F4F" or "Wildcat", "SBD" or "Dauntless")
		static const TSet<FString> Carried = { TEXT("F4F"), TEXT("Wildcat"), TEXT("SBD"), TEXT("Dauntless"), TEXT("TBD"), TEXT("Devastator"), TEXT("TBF"), TEXT("Avenger") };
		if (Nation == TEXT("USA") && Carried.Contains(Model))
		{
			Out = FColor::FromHex(TEXT("566A78")); // (the American navy's blue-grey, as the battle models' Dauntless)
			return true;
		}
		return false;
	}

	/** A colour as AirLight's paint number, and back. */
	static uint32_t ToneOf(const FColor& C)
	{
		return (static_cast<uint32_t>(C.R) << 24) | (static_cast<uint32_t>(C.G) << 16) | (static_cast<uint32_t>(C.B) << 8) | C.A;
	}
	static FColor ColourOf(uint32_t Tone)
	{
		return FColor(static_cast<uint8>(Tone >> 24), static_cast<uint8>(Tone >> 16), static_cast<uint8>(Tone >> 8), static_cast<uint8>(Tone));
	}

	/**
	 * An aircraft's light shape (AS1; Battle/AirLight), made from its far shape the first time it is asked for and kept
	 * beside it ("<shape>|light"): null where its far shape is light enough as it is (AirLight::LightMost), or it has none.
	 */
	static const FShape* LightOf(const FString& ShapeKey)
	{
		TMap<FString, FShape>& Kept = Shapes();
		const FString Key = ShapeKey + TEXT("|light");
		if (const FShape* Have = Kept.Find(Key))
		{
			return Have->Triangles.Num() > 0 ? Have : nullptr;
		}
		FShape Light;
		if (const FShape* Far = Kept.Find(ShapeKey + TEXT("|far")))
		{
			const int32 Most = AirLight::LightMost(Far->Triangles.Num() / 3);
			if (Most > 0 && Far->Colors.Num() == Far->Points.Num())
			{
				AirLight::Shape In;
				In.Points.reserve(static_cast<size_t>(Far->Points.Num()) * 3);
				for (const FVector& Point : Far->Points)
				{
					In.Points.insert(In.Points.end(), { Point.X, Point.Y, Point.Z });
				}
				In.Triangles.assign(Far->Triangles.GetData(), Far->Triangles.GetData() + Far->Triangles.Num());
				In.Tones.reserve(static_cast<size_t>(Far->Colors.Num()));
				for (const FColor& Colour : Far->Colors)
				{
					In.Tones.push_back(ToneOf(Colour));
				}
				const double Began = FPlatformTime::Seconds();
				// (AirLight::SpeckM: a far shape that will not come down with its marks on it is taken down again without
				// its pieces under a pixel there. The Fw 190's on Brian's Mac, 16 December 2026: her crosses' slabs and her
				// number's ribbons give up no triangle, 908 kept of 848 asked, so none was made. AIR-SCENE.md item 108.)
				const AirLight::Made Made = AirLight::Lighten(In, Most, 50.0, AirLight::SpeckM);
				// (one it could not take down to what was asked is one whose far shape it cannot read, and it comes out
				// torn (the rebuilt SM.79's of 23 November, 1,524 of 1,500, her fuselage gone to spikes): none is made,
				// and her copies past LightFromM keep her far shape)
				const int32 Count = Made.Kept > Most ? 0 : static_cast<int32>(Made.Tones.size());
				if (Count == 0)
				{
					UE_LOG(LogTheater, Warning, TEXT("Air battle: %s's light shape left unmade (%d triangles kept of %d asked): its copies past %.0f m keep its far shape."),
						*ShapeKey, Made.Kept, Most, AirLight::LightFromM);
				}
				Light.Points.Reserve(Count);
				Light.Normals.Reserve(Count);
				Light.Colors.Reserve(Count);
				for (int32 K = 0; K < Count; ++K)
				{
					const size_t I = static_cast<size_t>(K) * 3;
					Light.Points.Add(FVector(Made.Points[I], Made.Points[I + 1], Made.Points[I + 2]));
					Light.Normals.Add(FVector(Made.Normals[I], Made.Normals[I + 1], Made.Normals[I + 2]));
					Light.Colors.Add(ColourOf(Made.Tones[static_cast<size_t>(K)]));
				}
				if (Count > 0)
				{
					Light.Triangles.Append(Made.Triangles.data(), static_cast<int32>(Made.Triangles.size()));
					UE_LOG(LogTheater, Display, TEXT("Air battle: %s's light shape for its copies past %.0f m, %d triangles from its far shape's %d (%d asked), in %.1f ms."),
						*ShapeKey, AirLight::LightFromM, Made.Kept, Far->Triangles.Num() / 3, Most, (FPlatformTime::Seconds() - Began) * 1000.0);
					if (Made.Specks > 0)
					{
						UE_LOG(LogTheater, Display, TEXT("Air battle: %s's far shape would not come down whole, so its light shape is made without its %d pieces under %.2f m (%d triangles: its marks and its smallest fittings, each under a pixel from there)."),
							*ShapeKey, Made.Specks, AirLight::SpeckM, Made.SpeckTriangles);
					}
				}
			}
		}
		// (kept empty where there is none, so that it is not looked for again)
		Kept.Add(Key, MoveTemp(Light));
		const FShape* Laid = Kept.Find(Key);
		return Laid && Laid->Triangles.Num() > 0 ? Laid : nullptr;
	}

	/** A far shape's airscrews, each an even haze at its hub, as a section of a mesh's one level, "Haze" (StillOf says which). */
	static void HazeOn(FMeshDescription& D, const FShape& Shape)
	{
		FStaticMeshAttributes Attributes(D);
		auto Positions = Attributes.GetVertexPositions();
		auto Normals = Attributes.GetVertexInstanceNormals();
		auto Tangents = Attributes.GetVertexInstanceTangents();
		auto Signs = Attributes.GetVertexInstanceBinormalSigns();
		auto Colours = Attributes.GetVertexInstanceColors();
		auto Uvs = Attributes.GetVertexInstanceUVs();
		const FPolygonGroupID Hazed = D.CreatePolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Hazed] = TEXT("Haze");
		for (const FShape::FScrewAt& Screw : Shape.Screws)
		{
			const AirScrew::DiscMade Disc = Shape.bCloudVeil ? AirLooks::MakeCloudBlurDisc(Screw.Radius, Screw.Blades, Shape.CloudVeil)
				: Shape.bBlurDisc ? AirScrew::MakeBlurDisc(Screw.Radius, Screw.Blades) : AirScrew::MakeDisc(Screw.Radius, Screw.Blades, true);
			const int32 Many = static_cast<int32>(Disc.Points.size());
			TArray<FVertexInstanceID> Faces;
			Faces.SetNum(Many * 2);
			for (int32 I = 0; I < Many; ++I)
			{
				const FVertexID Vertex = D.CreateVertex();
				const AirScrew::Vec3& P = Disc.Points[static_cast<size_t>(I)];
				Positions[Vertex] = FVector3f(Screw.Hub + FVector(P.X, P.Y, P.Z));
				const FLinearColor Tone(FColor(Disc.Red[static_cast<size_t>(I)], Disc.Green[static_cast<size_t>(I)], Disc.Blue[static_cast<size_t>(I)], Disc.Alpha[static_cast<size_t>(I)]));
				for (int32 Side = 0; Side < 2; ++Side)
				{
					const FVertexInstanceID Corner = D.CreateVertexInstance(Vertex);
					Normals[Corner] = Side == 0 ? FVector3f::ForwardVector : -FVector3f::ForwardVector;
					Tangents[Corner] = FVector3f::RightVector;
					Signs[Corner] = 1.0f;
					Colours[Corner] = FVector4f(Tone);
					Uvs.Set(Corner, 0, FVector2f::ZeroVector);
					Faces[I * 2 + Side] = Corner;
				}
			}
			for (size_t T = 0; T + 2 < Disc.Triangles.size(); T += 3)
			{
				const int32 Side = T < Disc.Front ? 0 : 1;
				const FVertexInstanceID Three[3] = { Faces[Disc.Triangles[T] * 2 + Side], Faces[Disc.Triangles[T + 1] * 2 + Side], Faces[Disc.Triangles[T + 2] * 2 + Side] };
				D.CreateTriangle(Hazed, TArrayView<const FVertexInstanceID>(Three, 3));
			}
		}
	}

	/** (tc.Speed.QuickPlanes) HazeOn's points and triangles, for the drawing buffers, on the mesh's material Ink. */
	static void HazeStraight(StraightMesh::FLevel& To, const FShape& Shape, int32 Ink)
	{
		To.Begin(Ink);
		for (const FShape::FScrewAt& Screw : Shape.Screws)
		{
			const AirScrew::DiscMade Disc = Shape.bCloudVeil ? AirLooks::MakeCloudBlurDisc(Screw.Radius, Screw.Blades, Shape.CloudVeil)
				: Shape.bBlurDisc ? AirScrew::MakeBlurDisc(Screw.Radius, Screw.Blades) : AirScrew::MakeDisc(Screw.Radius, Screw.Blades, true);
			const uint32 First = static_cast<uint32>(To.Points.Num());
			for (size_t I = 0; I < Disc.Points.size(); ++I)
			{
				const AirScrew::Vec3& P = Disc.Points[I];
				for (int32 Side = 0; Side < 2; ++Side)
				{
					StraightMesh::FPoint& Corner = To.Points.AddDefaulted_GetRef();
					Corner.At = FVector3f(Screw.Hub + FVector(P.X, P.Y, P.Z));
					Corner.Normal = Side == 0 ? FVector3f::ForwardVector : -FVector3f::ForwardVector;
					Corner.Along = FVector3f::RightVector;
					Corner.Colour = FColor(Disc.Red[I], Disc.Green[I], Disc.Blue[I], Disc.Alpha[I]);
				}
			}
			for (size_t T = 0; T + 2 < Disc.Triangles.size(); T += 3)
			{
				const uint32 Side = T < Disc.Front ? 0 : 1;
				for (size_t K = 0; K < 3; ++K)
				{
					To.Corners.Add(First + static_cast<uint32>(Disc.Triangles[T + K]) * 2 + Side);
				}
			}
		}
	}

	/** (tc.Speed.QuickPlanes) A mesh the engine keeps, on these inks, with no collision, straight from one level. */
	static UStaticMesh* StraightOf(UObject* Owner, StraightMesh::FLevel&& Level, const TArray<FStaticMaterial>& Inks)
	{
		UStaticMesh* Made = NewObject<UStaticMesh>(Owner, MakeUniqueObjectName(Owner, UStaticMesh::StaticClass(), FName(TEXT("AirPlaneStill"))));
		Made->GetStaticMaterials() = Inks;
		TArray<StraightMesh::FLevel> Levels;
		Levels.Add(MoveTemp(Level));
		return StraightMesh::Build(*Made, Levels) ? Made : nullptr;
	}

	/** One level as a mesh the engine keeps, built fast, with no collision. */
	static UStaticMesh* BuiltOf(UObject* Owner, const FMeshDescription& D, const TArray<FStaticMaterial>& Inks)
	{
		UStaticMesh* Made = NewObject<UStaticMesh>(Owner, MakeUniqueObjectName(Owner, UStaticMesh::StaticClass(), FName(TEXT("AirPlaneStill"))));
		Made->GetStaticMaterials() = Inks;
		TArray<const FMeshDescription*> Levels;
		Levels.Add(&D);
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bMarkPackageDirty = false;
		Params.bBuildSimpleCollision = false;
		Params.bCommitMeshDescription = false;
		Params.bFastBuild = true;
		Made->BuildFromMeshDescriptions(Levels, Params);
		return Made;
	}

	/** That haze as a mesh of its own (the row "flyFarPaint": her skin there is another, AirBattleFar.inl); null for a shape with no airscrews out of it. */
	static UStaticMesh* HazeStillOf(UObject* Owner, const FShape& Shape, UMaterialInterface* Haze)
	{
		if (!Owner || !Haze || Shape.Screws.Num() == 0)
		{
			return nullptr;
		}
		if (AirHull::Straight())
		{
			StraightMesh::FLevel Level;
			HazeStraight(Level, Shape, 0);
			return StraightOf(Owner, MoveTemp(Level), { FStaticMaterial(Haze, TEXT("Haze")) });
		}
		FMeshDescription D;
		FStaticMeshAttributes Attributes(D);
		Attributes.Register();
		Attributes.GetVertexInstanceUVs().SetNumChannels(1);
		HazeOn(D, Shape);
		return BuiltOf(Owner, D, { FStaticMaterial(Haze, TEXT("Haze")) });
	}

	/**
	 * A shape as a mesh the engine keeps (AS1: the aircraft's copies): its points, facings and colours (sRGB bytes, as
	 * the procedural meshes carry them; the material makes them linear), all on Ink. Null for a shape with no triangles.
	 * Built as the ground battle builds its crowds' (LandVat), fast, with no collision.
	 */
	static UStaticMesh* StillOf(UObject* Owner, const FShape& Shape, UMaterialInterface* Ink, UMaterialInterface* Haze = nullptr)
	{
		const int32 Count = Shape.Points.Num();
		if (!Owner || !Ink || Count == 0 || Shape.Triangles.Num() < 3 || Shape.Colors.Num() != Count)
		{
			return nullptr;
		}
		if (AirHull::Straight())
		{
			// (tc.Speed.QuickPlanes: the same points and triangles in the same order as below, for the drawing buffers)
			StraightMesh::FLevel Level;
			Level.Points.SetNum(Count);
			for (int32 I = 0; I < Count; ++I)
			{
				StraightMesh::FPoint& Corner = Level.Points[I];
				Corner.At = FVector3f(Shape.Points[I]);
				Corner.Normal = Shape.Normals.IsValidIndex(I) ? FVector3f(Shape.Normals[I]).GetSafeNormal(1e-6f, FVector3f::UpVector) : FVector3f::UpVector;
				const FVector3f Across = FMath::Abs(Corner.Normal.Z) < 0.9f ? FVector3f::UpVector : FVector3f::ForwardVector;
				Corner.Along = FVector3f::CrossProduct(Across, Corner.Normal).GetSafeNormal(1e-6f, FVector3f::ForwardVector);
				Corner.Uv = Shape.Sheen.Num() == Count ? FVector2f(static_cast<float>(Shape.Sheen[I].X), static_cast<float>(Shape.Sheen[I].Y)) : FVector2f::ZeroVector;
				Corner.Colour = Shape.Colors[I];
			}
			Level.Begin(0);
			Level.Corners.Reserve(Shape.Triangles.Num());
			for (int32 T = 0; T + 2 < Shape.Triangles.Num(); T += 3)
			{
				const int32 A = Shape.Triangles[T], B = Shape.Triangles[T + 1], C = Shape.Triangles[T + 2];
				if (Shape.Points.IsValidIndex(A) && Shape.Points.IsValidIndex(B) && Shape.Points.IsValidIndex(C) && A != B && B != C && A != C)
				{
					Level.Corners.Append({ static_cast<uint32>(A), static_cast<uint32>(B), static_cast<uint32>(C) });
				}
			}
			if (Level.Corners.Num() == 0)
			{
				return nullptr;
			}
			TArray<FStaticMaterial> StraightInks = { FStaticMaterial(Ink, TEXT("Ink")) };
			if (Haze && Shape.Screws.Num() > 0)
			{
				HazeStraight(Level, Shape, 1);
				StraightInks.Add(FStaticMaterial(Haze, TEXT("Haze")));
			}
			return StraightOf(Owner, MoveTemp(Level), StraightInks);
		}
		FMeshDescription D;
		FStaticMeshAttributes Attributes(D);
		Attributes.Register();
		auto Positions = Attributes.GetVertexPositions();
		auto Normals = Attributes.GetVertexInstanceNormals();
		auto Tangents = Attributes.GetVertexInstanceTangents();
		auto Signs = Attributes.GetVertexInstanceBinormalSigns();
		auto Colours = Attributes.GetVertexInstanceColors();
		auto Uvs = Attributes.GetVertexInstanceUVs();
		Uvs.SetNumChannels(1);
		const FPolygonGroupID Group = D.CreatePolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Ink");
		D.ReserveNewVertices(Count);
		D.ReserveNewVertexInstances(Count);
		D.ReserveNewTriangles(Shape.Triangles.Num() / 3);
		TArray<FVertexInstanceID> Corners;
		Corners.SetNum(Count);
		for (int32 I = 0; I < Count; ++I)
		{
			const FVertexID Vertex = D.CreateVertex();
			Positions[Vertex] = FVector3f(Shape.Points[I]);
			const FVertexInstanceID Corner = D.CreateVertexInstance(Vertex);
			const FVector3f Normal = Shape.Normals.IsValidIndex(I) ? FVector3f(Shape.Normals[I]).GetSafeNormal(1e-6f, FVector3f::UpVector) : FVector3f::UpVector;
			Normals[Corner] = Normal;
			// (no normal map: any tangent across the facing will do)
			const FVector3f Across = FMath::Abs(Normal.Z) < 0.9f ? FVector3f::UpVector : FVector3f::ForwardVector;
			Tangents[Corner] = FVector3f::CrossProduct(Across, Normal).GetSafeNormal(1e-6f, FVector3f::ForwardVector);
			Signs[Corner] = 1.0f;
			Colours[Corner] = FVector4f(FLinearColor(Shape.Colors[I]));
			// (her own finish, the rows flyB17Sheen and flyMustangMetal: zero for every other shape, as before)
			Uvs.Set(Corner, 0, Shape.Sheen.Num() == Count ? FVector2f(static_cast<float>(Shape.Sheen[I].X), static_cast<float>(Shape.Sheen[I].Y)) : FVector2f::ZeroVector);
			Corners[I] = Corner;
		}
		int32 Laid = 0;
		for (int32 T = 0; T + 2 < Shape.Triangles.Num(); T += 3)
		{
			const int32 A = Shape.Triangles[T], B = Shape.Triangles[T + 1], C = Shape.Triangles[T + 2];
			if (!Corners.IsValidIndex(A) || !Corners.IsValidIndex(B) || !Corners.IsValidIndex(C) || A == B || B == C || A == C)
			{
				continue;
			}
			const FVertexInstanceID Three[3] = { Corners[A], Corners[B], Corners[C] };
			D.CreateTriangle(Group, TArrayView<const FVertexInstanceID>(Three, 3));
			++Laid;
		}
		if (Laid == 0)
		{
			return nullptr;
		}
		// (the row "flyPropSpin": each airscrew an even haze at its hub, a second section on its own see-through ink, Haze;
		// the far shape's only, the light shape has no screws. Each face its own corners, facing its own way. A far shape
		// the row "flyPropBlur" stripped draws the faint grey disc in its place, bBlurDisc.)
		const bool bHaze = Haze && Shape.Screws.Num() > 0;
		if (bHaze)
		{
			HazeOn(D, Shape);
		}
		TArray<FStaticMaterial> Inks = { FStaticMaterial(Ink, TEXT("Ink")) };
		if (bHaze)
		{
			Inks.Add(FStaticMaterial(Haze, TEXT("Haze")));
		}
		return BuiltOf(Owner, D, Inks);
	}
}

/** The row "flyBombLook" as the battle has it, or as it will be read (the shapes are made ready before it opens). */
static bool BombLookNow(const FAirBattleState& Held)
{
	return Held.BombLookOn == 1 || (Held.BombLookOn < 0 && FLandLive::RuleNow(TEXT("flyBombLook")));
}

FString AAirBattle::ShapeFor(const FString& Model, const FString& Nation, bool bFighter, double Span, bool bTorpedo, bool bTriangle, int32 Own)
{
	// A sculpted model has two shapes: its far one (a few thousand points) for every aircraft, and its near one (tens
	// of thousands) made only for those that come near the eye (PlaneNear): two hundred aircraft at the near shape were
	// millions of points. A stand-in is sized to the battle's span, so each span is a shape of its own (a Kate is not a
	// Val's size), and wears its navy's paint.
	const FString Name = ModelFor(Model, Nation, bFighter);
	// (the finer plain bomber of the row flyPlanesFine, "BomberFine:SOV", the same stand-in drawn from her newer file)
	const bool bStandIn = Name.StartsWith(TEXT("Fighter:")) || Name.StartsWith(TEXT("Bomber:")) || Name.StartsWith(TEXT("BomberFine:"));
	// (a model with paint by date is a shape of its own in each of its schemes: a battle of 1944 does not take the shape
	// painted for one of 1943)
	const int32 Scheme = FMiniatureMesh::SchemeOf(Name);
	// (and one of a torpedo group a shape of its own: a model with both loads in its file carries its torpedo there,
	// its bombs anywhere else; FMiniatureMesh::bTorpedoLoad)
	// (and with the Battle rules card's "Turning airscrews" on, a shape of its own too, its far shape without its blades:
	// the shapes are kept for the whole run, and a battle with the row off must draw what it drew before; so too with
	// "Far airscrews a faint blur", its far shape without its blades and blur disc, its near one without the marks)
	const bool bScrews = PropSpinOn();
	const bool bBlur = PropBlurOn();
	// (and with "Running airscrews seen over bright cloud" as well, the far shape's faint disc drawn by its law: a shape
	// of its own, so that a battle with the row off draws what it drew before)
	const bool bOverCloud = bBlur && PropCloudOn();
	// (and so with the aircraft's looks of 11 December (Battle/AirLooks.h): "Airscrews a soft blur close to", no blur disc
	// solid anywhere; "Wing marks lie on the skin", her marks laid on its curve)
	const bool bSoft = PropSoftOn();
	const bool bFit = State && State->MarkFitOn == 1;
	// (and with "Shadow in the aircraft's corners" on, a shape of its own, each point's paint darkened by its file's
	// baked shade: the row flyPlaneShade, FMiniatureMesh::bPlaneShade)
	const bool bShade = State && State->PlaneShadeOn == 1;
	const FString KeyBefore = (bStandIn ? FString::Printf(TEXT("%s@%.1f|%s"), *Name, Span, *Model) : Name) + (Scheme > 0 ? FString::Printf(TEXT("|scheme%d"), Scheme) : FString())
		+ (bTorpedo ? TEXT("|torpedo") : TEXT("")) + (bBlur ? TEXT("|blur") : TEXT("")) + (bScrews ? TEXT("|screws") : TEXT(""));
	// (and with the Battle rules card's "B-17 paint sheen" on, the finer B-17 a shape of her own, her paint's own finish in
	// its first texture coordinate (SheenOnto): read as the battle began (B17SheenRead); off, the key is what it was. Its
	// "Silver Mustang": a Mustang drawn from her bare metal file (ModelFor's name) carries that file's own finish the
	// same way; its name is already its own, so no key is added)
	const bool bSheen = State && State->B17SheenOn == 1 && SheenNow && Name.StartsWith(AirParts::Wide(AirShow::FileOf("B17", true)) + TEXT(":"));
	const bool bBare = State && State->MustangMetalOn == 1 && BareNow && Name.StartsWith(TEXT("MustangBare:"));
	FString ShapeKey = KeyBefore + (bSoft ? TEXT("|soft") : TEXT("")) + (bFit ? TEXT("|fit") : TEXT("")) + (bOverCloud ? TEXT("|cloud") : TEXT(""))
		+ (bShade ? FString::Printf(TEXT("|shade%d"), FMath::RoundToInt(State->PlaneShadeStrength * 100.0)) : FString());
	if (bSheen)
	{
		ShapeKey += TEXT("|sheen");
	}
	// (and with "Aircraft that look flown" on, a shape of its own, dirtied by the strengths asked: the row flyPlaneGrit,
	// FMiniatureMesh::bPlaneGrit. Never the new B-17 of the row flyB17New, who carries her dirt on her own painted
	// sheets: her far shape and her marks take their colours from this build of her, and would be dirtied twice)
	const bool bGrit = State && State->PlaneGritOn == 1 && !AirGrit::OwnPaint(TCHAR_TO_UTF8(*Name));
	// (and each aircraft her own share of it, Own (AirGrit::OwnOf of her number): a shape of its own a share, share 0's
	// key the one the type's had before there were shares)
	AirGrit::Law GritLaw = bGrit ? State->PlaneGritLaw : AirGrit::Law();
	GritLaw.Own = bGrit ? AirGrit::OwnIn(Own) : 0;
	const FString GritKey = bGrit ? FString::Printf(TEXT("|grit%d"), AirGrit::KeyOf(GritLaw)) : FString();
	ShapeKey += GritKey;
	// (and with "Bombs as the real ones were" on, a bomber a shape of its own, the store slung under her lifted out of her
	// near shape to be hung as the real one and to go as it falls: with the row off she is drawn as she was before)
	const bool bHang = State && !bFighter && BombLookNow(*State);
	if (bHang)
	{
		ShapeKey += TEXT("|hang");
	}
	// (and with "See-through glass" on, its material found, a shape of its own, its panes and its lining apart from it; but
	// for a type named among those whose glass stays painted, AirGlass::StillPainted)
	const bool bGlass = State && State->GlassOn == 1 && GlassInk && !AirGlass::StaysPainted(TCHAR_TO_UTF8(*Name), State->GlassNot);
	if (bGlass)
	{
		ShapeKey += TEXT("|glass");
	}
	// (and with "Guns and turrets follow their fire" on, a bomber a shape of its own, her gun positions apart from it)
	const bool bGuns = State && !bFighter && State->GunsTurnOn == 1;
	if (bGuns)
	{
		ShapeKey += TEXT("|guns");
	}
	// (and one of a type that wears painted sheets, AirBattleSkins.inl, a shape of its own: its near shape, not itself drawn, has
	// none of the row flyPlaneGrit's dirt, which its sheets carry; its far shape has it as before)
	const bool bSkin = !bStandIn && SkinFor(Name).IsValid();
	if (bSkin)
	{
		ShapeKey += TEXT("|skin");
	}
	// (and with the new B-17 on, one of a group that wore its letter on a triangle a shape of her own: AirHullOwn::OnTriangle)
	const bool bOnTriangle = bTriangle && State && State->B17NewOn == 1 && Name.StartsWith(AirParts::Wide(AirShow::FileOf("B17", true)) + TEXT(":"));
	if (bOnTriangle)
	{
		ShapeKey += TEXT("|triangle");
	}
	// (her corners' light for her sheen: the same baked shade the miniatures lay on her colour, at the same strength)
	const double SheenShadeBy = bShade ? State->PlaneShadeStrength : 0.0;
	TMap<FString, AirParts::FShape>& Shapes = AirParts::Shapes();
	if (!Shapes.Contains(ShapeKey))
	{
		// (Waste, 25 December 2026, tc.Speed.AirFileOnce: her files' texts, read once for all her parts' readers, are let
		// go with this)
		ON_SCOPE_EXIT
		{
			AirParts::ForgetModelFileTexts();
		};
		THEATER_SPEED_SCOPE(AirShapeMade);
		FMiniatureMesh::bTorpedoLoad = bTorpedo;
		FMiniatureMesh::bMarkFit = bFit;
		FMiniatureMesh::bGroupTriangle = bOnTriangle;
		FMiniatureMesh::bPlaneShade = bShade;
		FMiniatureMesh::PlaneShadeBy = bShade ? static_cast<float>(State->PlaneShadeStrength) : 1.0f;
		FMiniatureMesh::bPlaneGrit = bGrit;
		if (bGrit)
		{
			FMiniatureMesh::PlaneGritBy[0] = State->PlaneGritLaw.Soot;
			FMiniatureMesh::PlaneGritBy[1] = State->PlaneGritLaw.Film;
			FMiniatureMesh::PlaneGritBy[2] = State->PlaneGritLaw.Lines;
			FMiniatureMesh::PlaneGritBy[3] = State->PlaneGritLaw.Tone;
			FMiniatureMesh::PlaneGritBy[4] = State->PlaneGritLaw.Marks;
			FMiniatureMesh::PlaneGritOwn = GritLaw.Own;
		}
		// (an aircraft in the battle is seen close: it wears its country's own layered mark where the map keeps the simpler
		// one drawn by hand, Sweden's three crowns (UnitTable::SetCloseMarks, as the parade does); put back after)
		const bool bCloseBefore = ::UnitTable::CloseMarks();
		::UnitTable::SetCloseMarks(true);
		ON_SCOPE_EXIT
		{
			::UnitTable::SetCloseMarks(bCloseBefore);
			FMiniatureMesh::bMarkFit = false;
			FMiniatureMesh::bGroupTriangle = false;
			FMiniatureMesh::bPlaneShade = false;
			FMiniatureMesh::PlaneShadeBy = 1.0f;
			FMiniatureMesh::bPlaneGrit = false;
			for (double& GritBy : FMiniatureMesh::PlaneGritBy)
			{
				GritBy = 1.0;
			}
			FMiniatureMesh::PlaneGritOwn = 0;
		};
		// (Speed, 26 December 2026, tc.Speed.QuickPlanes: a painted type's near shape has none of the dirt, so it is the same
		// in every share of it. The one made for her first share is taken over whole, her far one laid beside it for this one's
		// dirt: over Bremen on 24 December three types were made twice so, the second time 540 ms of the opening's black.)
		static TMap<FString, FString> FirstShares;
		const FString Shared = bGrit && bSkin && AirHull::Straight() ? ShapeKey.Replace(*GritKey, TEXT("|grit")) : FString();
		const FString* const FirstShare = Shared.IsEmpty() ? nullptr : FirstShares.Find(Shared);
		const bool bTaken = FirstShare && Shapes.Contains(*FirstShare) && Shapes.Contains(*FirstShare + TEXT("|far"));
		FMiniatureMesh Made;
		if (!bTaken)
		{
			TGuardValue<bool> Dirtied(FMiniatureMesh::bPlaneGrit, bGrit && !bSkin); // (her far shape below as dirty as the row has it)
			Made.Vehicle(Name, FVector::ZeroVector, UnitsPerMetre, 0.0, true);
		}
		AirParts::FShape Near;
		if (bTaken)
		{
			Near = Shapes.FindChecked(*FirstShare);
		}
		if (bTaken || Made.Vertices.Num() > 0)
		{
			// (to the battle's span: a stand-in's own size is the plain machine's, not this one's)
			const FBox Box(Made.Vertices);
			const FVector Middle = bTaken ? Near.Middle : Box.GetCenter();
			const double Across = FMath::Max(1.0, Box.GetSize().Y);
			const double Fit = bTaken ? Near.Fit : bStandIn ? Span * UnitsPerMetre / Across : 1.0;
			// (her own finish, before her bay is lifted out, so that its doors and load carry it too: the B-17's sheen,
			// her marks in her coat's finish; the silver Mustang's bare metal, her marks satin with no metal)
			const AirSheen::Carried SheenMarks = bSheen ? AirSheen::Carry(SheenNow->CoatGloss, SheenNow->CoatMetal, 1.0)
				: bBare ? AirSheen::Carry(BareNow->MarkGloss, BareNow->MarkMetal, 1.0) : AirSheen::Carried();
			FString Kind, Whose;
			Name.Split(TEXT(":"), &Kind, &Whose);
			FColor Navy;
			const bool bNavy = bStandIn && AirParts::NavyCoat(Nation, Model, Navy);
			if (!bTaken)
			{
				Near = AirParts::ShapeOf(Made, Middle, Fit);
				if (bSheen)
				{
					AirParts::SheenOnto(Near, SheenNow->Near, SheenNow->NearShade, SheenShadeBy, SheenMarks, Made.GritShine);
				}
				else if (bBare)
				{
					AirParts::SheenOnto(Near, BareNow->Near, BareNow->NearShade, SheenShadeBy, SheenMarks, Made.GritShine);
				}
				if (DiscInk)
				{
					AirParts::TakeScrews(Near, Made, Kind, Middle, Fit, UnitsPerMetre, bBlur);
				}
				// (the row "flyPropSoft": where its airscrews could not be found to turn, its modeller's blur disc goes all the
				// same, and its blades stand still as before: never a solid disc)
				if (bSoft && Near.Screws.Num() == 0 && AirParts::TakeBlurOnly(Near, Made, Kind, false))
				{
					UE_LOG(LogTheater, Warning, TEXT("Air battle: airscrews a soft blur: %s's airscrews are not found to turn, so close to its blades stand still; its blur disc is taken out."), *ShapeKey);
				}
				if (bNavy)
				{
					AirParts::Recoat(Near.Colors, FMiniatureMesh::VehicleColour(Nation).ToFColor(true), Navy);
				}
				// (its bay's doors and racked load, lifted out to turn and to go: after its coat, so that they wear it)
				AirParts::TakeBay(Near, Made, Kind, Middle, Fit, UnitsPerMetre, !bHang ? nullptr : bTorpedo ? TEXT("torpedo") : TEXT("bombs"));
				// (a painted type's pack leaves its load to the scene, AirBattleSkins.inl: with the row "flyBombLook" off too, the
				// store slung under it is a piece of its own, drawn from its file)
				if (bSkin && !bHang && !bFighter && Near.Racked.Points.Num() == 0)
				{
					AirParts::TakeBay(Near, Made, Kind, Middle, Fit, UnitsPerMetre, bTorpedo ? TEXT("torpedo") : TEXT("bombs"));
				}
				// (its kill slots are read from its file when an ace first needs them, as its points were brought in)
				Near.Kind = Kind;
				Near.Skin = bSkin ? Name : FString();
				Near.Middle = Middle;
				Near.Fit = Fit;
			}
			// (the stand-ins too: the plain Fighter and Bomber models have far parts, and they are half of each battle)
			FMiniatureMesh Far;
			if (Far.Sculpted(Kind, Whose, FVector::ZeroVector, UnitsPerMetre, 0.0, true) && Far.Vertices.Num() > 0 && (bTaken || Far.Vertices.Num() < Made.Vertices.Num()))
			{
				// (about the same middle and the same size as the near shape's, so that the change from one to the
				// other does not jump)
				AirParts::FShape Away = AirParts::ShapeOf(Far, Middle, Fit);
				if (bSheen)
				{
					AirParts::SheenOnto(Away, SheenNow->Far, SheenNow->FarShade, SheenShadeBy, SheenMarks, Far.GritShine);
				}
				else if (bBare)
				{
					AirParts::SheenOnto(Away, BareNow->Far, BareNow->FarShade, SheenShadeBy, SheenMarks, Far.GritShine);
				}
				if (bNavy)
				{
					AirParts::Recoat(Away.Colors, FMiniatureMesh::VehicleColour(Nation).ToFColor(true), Navy);
				}
				// (the row "flyPropSpin": its airscrews out of the far shape as well, to turn as its copies' haze; only with
				// the haze's ink there to draw them, else the far shape keeps its blades: never no airscrew at all. The row
				// "flyPropBlur" the same, its copies drawing the faint grey disc in their place, bBlurDisc.)
				bool bFarTaken = false;
				if ((bScrews || bBlur) && Near.Screws.Num() > 0 && ScrewHazeInk())
				{
					const int32 Before = Away.Triangles.Num() / 3;
					const TCHAR* Row = bBlur ? TEXT("far airscrews a faint blur") : TEXT("turning airscrews");
					if (AirParts::TakeFarScrews(Away, Far, Near, Kind, Middle, Fit))
					{
						bFarTaken = true;
						Away.bBlurDisc = bBlur;
						// (the row "flyPropOverCloud": that faint disc taking the share of the light behind it that reads
						// over a bright cloud deck)
						Away.bCloudVeil = bOverCloud;
						if (bOverCloud)
						{
							Away.CloudVeil = CloudLawOf(*State);
						}
						UE_LOG(LogTheater, Display, TEXT("Air battle: %s: %s's far shape %d triangles, %d after its %d airscrews' blades and blur disc are taken out."),
							Row, *ShapeKey, Before, Away.Triangles.Num() / 3, Away.Screws.Num());
					}
					else
					{
						UE_LOG(LogTheater, Warning, TEXT("Air battle: %s: %s's far airscrews are not its near ones, so its far shape keeps its blades standing still."), Row, *ShapeKey);
					}
				}
				// (the row "flyPropSoft": a far shape that keeps its blades (the rows above off, M_ScrewHaze missing, or its
				// far screws not its near ones) loses its modeller's blur disc all the same, drawn solid on the copies' ink:
				// Brian's four black discs of 10 December)
				if (bSoft && !bFarTaken && AirParts::TakeBlurOnly(Away, Far, Kind, true))
				{
					UE_LOG(LogTheater, Display, TEXT("Air battle: airscrews a soft blur: %s's far shape keeps its blades but not its blur disc (no haze to draw in its place)."), *ShapeKey);
				}
				Shapes.Add(ShapeKey + TEXT("|far"), MoveTemp(Away));
				// (the row "flyGlass": her panes out of her near shape, and the walls about them lined; after all else is out, and
				// only for one with a far shape too: PlaneNear draws the panes, and one shape alone is never handed to it)
				if (bGlass && !bTaken && AirParts::TakePanes(Near, Made, Kind, Middle, Fit, UnitsPerMetre))
				{
					UE_LOG(LogTheater, Display, TEXT("Air battle: see-through glass: %s: %d triangles of glass see-through, %d of wall about them drawn facing in as well."),
						*ShapeKey, Near.Panes.Triangles.Num() / 3, Near.Lining.Triangles.Num() / 3);
				}
				// (the row "flyGunsTurn": her turrets and hand guns out of what is left of it, each to turn; as the panes, only for
				// one with a far shape)
				if (bGuns && !bTaken)
				{
					AirParts::TakeGuns(Near, Made, Kind, Middle, Fit, UnitsPerMetre);
					int32 GunTriangles = 0;
					for (const AirParts::FShape::FPiece& Gun : Near.Guns)
					{
						GunTriangles += Gun.Triangles.Num() / 3;
					}
					UE_LOG(LogTheater, Display, TEXT("Air battle: guns follow their fire: %s: %d gun positions that turn, %d triangles, %d points of their glass."),
						*ShapeKey, Near.Guns.Num(), GunTriangles, Near.GunPanes.Num());
				}
			}
		}
		FMiniatureMesh::bTorpedoLoad = false;
		Shapes.Add(ShapeKey, MoveTemp(Near));
		if (!Shared.IsEmpty() && !bTaken)
		{
			FirstShares.Add(Shared, ShapeKey);
		}
	}
	return ShapeKey;
}

#include "Battle/AirBattleHull.inl"
#include "Battle/AirBattleSkins.inl"
#include "Battle/AirBattleFar.inl"
#include "Battle/AirBattleWreck.inl"

UProceduralMeshComponent* AAirBattle::PlaneMesh(int32 Key, const FString& Model, const FString& Nation, bool bFighter, double Span, bool bTorpedo, bool bTriangle)
{
	TArray<FPlaneMade::FMark> Struck; // (an aircraft made again keeps the strikes it took, laid again on its new skin)
	if (TObjectPtr<UProceduralMeshComponent>* Found = Planes.Find(Key))
	{
		const FPlaneMade* Was = PlaneMade.Find(Key);
		if (*Found && Was && Was->Model == Model && Was->Span == Span)
		{
			return Found->Get();
		}
		// (made before a view named its model, the place's main one standing in: made again as its own)
		if (*Found)
		{
			(*Found)->DestroyComponent();
		}
		if (FPlaneMade* Old = PlaneMade.Find(Key))
		{
			for (const TWeakObjectPtr<UProceduralMeshComponent>& Disc : Old->Discs)
			{
				if (Disc.IsValid())
				{
					Disc->DestroyComponent();
				}
			}
			HullDrop(*Old); // (the row "flyB17New": her parts' meshes)
			LiftMarks(*Old);
			if (Old->Tally.IsValid())
			{
				Old->Tally->DestroyComponent();
			}
			if (Old->NoseArt.IsValid())
			{
				Old->NoseArt->DestroyComponent();
			}
			if (Old->StrikeSkin.IsValid())
			{
				Old->StrikeSkin->DestroyComponent(); // (the row "flyHitSkin": laid again on her new skin)
			}
			Struck = MoveTemp(Old->Marks);
			for (FPlaneMade::FMark& Mark : Struck)
			{
				Mark.bOnSkin = false;
			}
		}
		Planes.Remove(Key);
		PlaneMade.Remove(Key);
	}
	// (her own share of the dirt of the row flyPlaneGrit, by her number: no two numbered one after the other the same)
	const FString ShapeKey = ShapeFor(Model, Nation, bFighter, Span, bTorpedo, bTriangle, State ? AirGrit::OwnOf(Key, State->PlaneGritOwns) : 0);
	TMap<FString, AirParts::FShape>& Shapes = AirParts::Shapes();
	// (her bay's racked load, for where her stick's bombs leave her: the flight core's BaysOf, in metres forward, to the
	// right and up from the point she is drawn about; the shape has her nose toward -X and her right hand at -Y)
	const AirParts::FShape* Bayed = Shapes.Find(ShapeKey);
	if (State && Bayed && Bayed->Doors.Num() == 2 && Bayed->Racked.Points.Num() > 0)
	{
		const FBox Load(Bayed->Racked.Points);
		AirShow::Show::BayPlace Bay;
		Bay.Fore = -Load.Min.X / UnitsPerMetre;
		Bay.Aft = -Load.Max.X / UnitsPerMetre;
		Bay.Up = Load.GetCenter().Z / UnitsPerMetre;
		Bay.Half = FMath::Clamp(Load.GetExtent().Y / UnitsPerMetre * 0.5, 0.1, 0.4);
		State->Show.BaysOf[AirParts::Narrow(Model)] = Bay;
	}
	// (the row "flyBombLook": her load hung as the real bombs she lets go, as many as she lets go, each leaving her from
	// its own place: the flight core's HungOf. A load that cannot be hung so stays her file's own.)
	FString HungKey;
	if (State && !bFighter && Bayed && Bayed->Racked.Points.Num() > 0 && BombLookNow(*State))
	{
		const std::string Flown = AirParts::DrawnAs(AirParts::Narrow(Model));
		const AirBombs::Load Carried = AirBombs::LoadFor(Flown, AirParts::Narrow(Nation), bTorpedo);
		const int32 Many = bTorpedo ? 1 : AirShow::Show::BombsOf(Flown, Span, false);
		HungKey = ShapeKey + FString::Printf(TEXT("|hung%d x%d"), Carried.Sort, Many);
		if (!AirParts::Hungs().Contains(HungKey))
		{
			AirParts::Hungs().Add(HungKey, AirParts::HangLoad(*Bayed, Carried.Sort, Many, Carried.bTailFirst, UnitsPerMetre));
			const AirParts::FHung& Fresh = AirParts::Hungs()[HungKey];
			UE_LOG(LogTheater, Display, TEXT("Air battle: bombs as the real ones were: %s's load hung: %d of them, %d to be seen from under her, %d triangles (her file's own %d)."),
				*ShapeKey, static_cast<int32>(Fresh.Load.At.size()), static_cast<int32>(Fresh.Load.Seen), Fresh.Triangles.Num() / 3, Bayed->Racked.Triangles.Num() / 3);
		}
		const AirParts::FHung& Racked = AirParts::Hungs()[HungKey];
		if (Racked.Triangles.Num() == 0)
		{
			HungKey.Reset();
		}
		else
		{
			std::vector<AirShow::Vec> Places;
			for (const AirBombs::Station& Each : Racked.Load.At)
			{
				Places.push_back(AirShow::Vec(Each.At.X, Each.At.Y, Each.At.Z));
			}
			State->Show.HungOf[AirShow::Show::HungKey(Flown, bTorpedo)] = Places;
		}
	}
	const AirParts::FShape* Far = Shapes.Find(ShapeKey + TEXT("|far"));
	const AirParts::FShape* First = Far ? Far : Shapes.Find(ShapeKey);
	// (a name of its own: one made again for its own model must not take the name of the one just taken down)
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, MakeUniqueObjectName(this, UProceduralMeshComponent::StaticClass(), *FString::Printf(TEXT("AirPlane_%d"), Key)));
	Mesh->SetupAttachment(Root);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(true);
	// (lit by the light thrown up from under the eye, UnderLight, as well as the day's)
	Mesh->LightingChannels.bChannel1 = true;
	Mesh->bUseAsyncCooking = false;
	Mesh->RegisterComponent();
	if (First && First->Points.Num() > 0)
	{
		Mesh->CreateMeshSection(0, First->Points, First->Triangles, First->Normals, AirParts::UvOf(First->Sheen, First->Points.Num()), First->Colors, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, InkFor(ShapeKey, false));
	}
	Planes.Add(Key, Mesh);
	FPlaneMade Made;
	Made.Model = Model;
	Made.Span = Span;
	Made.Shape = ShapeKey;
	Made.Hung = HungKey;
	Made.bTwoShapes = Far != nullptr;
	Made.bFine = ShapeKey.StartsWith(AirParts::Wide(AirShow::FileOf("B17", true)) + TEXT(":")); // (the finer B-17: her close-up copies counted, B17FineNearRoom)
	Made.bPlanesFine = AirShow::IsFinePlaneShape(AirParts::Narrow(ShapeKey)); // (the finer eight, row flyPlanesFine: theirs counted, PlanesFineNearRoom)
	Made.Phase = static_cast<double>(GetTypeHash(Key) % 360u);
	Made.Marks = MoveTemp(Struck);
	Made.Shape = UnitColoursShape(Key, Mesh, Made.Shape, Shapes); // (a group's earned colours: AirBattleUnitColours.inl)
	HullPaint(Made.Shape); // (the row "flyB17New": her stars, number and colours laid on her painted skin, aside)
	SkinPaint(Made.Shape); // (and any other painted aircraft's on hers; nothing for one that is not)
	Made.Far = FarPaint(Made.Shape); // (the row "flyFarPaint": and on what either is past 300 m)
	PlaneMade.Add(Key, Made);
	return Mesh;
}

void AAirBattle::PlaneNear(int32 Key, UProceduralMeshComponent* Mesh, bool bNear)
{
	FPlaneMade* Made = PlaneMade.Find(Key);
	if (!Mesh || !Made || !Made->bTwoShapes || Made->bNear == bNear)
	{
		return;
	}
	if (bNear && !Made->bNearMade)
	{
		THEATER_SPEED_SCOPE(AirNearMade);
		const AirParts::FShape* Near = AirParts::Shapes().Find(Made->Shape);
		if (!Near || Near->Points.Num() == 0)
		{
			return;
		}
		// (the row "flyB17New": her own meshes hung in place of this section, her doors' and her guns')
		Made->bHull = HullHang(Key, Mesh, *Made);
		Made->bHull = Made->bHull || SkinHang(Key, Mesh, *Made); // (and any other painted aircraft's, AirBattleSkins.inl)
		if (!Made->bHull)
		{
			Mesh->CreateMeshSection(1, Near->Points, Near->Triangles, Near->Normals, AirParts::UvOf(Near->Sheen, Near->Points.Num()), Near->Colors, TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(1, InkFor(Made->Shape, false));
		}
		Made->bNearMade = true;
		// (its bay: the two doors, sections 2 and 3, turned by Draw as the flight core opens them; the racked load, 4)
		for (int32 K = 0; K < Near->Doors.Num() && !Made->bHull; ++K)
		{
			const AirParts::FShape::FPiece& Door = Near->Doors[K];
			Mesh->CreateMeshSection(2 + K, Door.Points, Door.Triangles, Door.Normals, AirParts::UvOf(Door.Sheen, Door.Points.Num()), Door.Colors, TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(2 + K, InkFor(Made->Shape, false));
		}
		// (the row "flyBombLook": the real bombs in the racked load's place, on the falling ones' own ink; one slung outside
		// too, section 4 with no doors before it)
		const AirParts::FHung* HungHere = Made->Hung.IsEmpty() ? nullptr : AirParts::Hungs().Find(Made->Hung);
		if (HungHere)
		{
			Mesh->CreateMeshSection(4, AirParts::HungLeft(*HungHere, Made->HungAway), HungHere->Triangles, HungHere->Normals, TArray<FVector2D>(), HungHere->Colors, TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(4, PlainInk);
		}
		else if ((Near->Doors.Num() == 2 || !Near->Skin.IsEmpty()) && Near->Racked.Triangles.Num() > 0) // (a painted type's, slung too)
		{
			Mesh->CreateMeshSection(4, Near->Racked.Points, Near->Racked.Triangles, Near->Racked.Normals, AirParts::UvOf(Near->Racked.Sheen, Near->Racked.Points.Num()), Near->Racked.Colors, TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(4, InkFor(Made->Shape, false));
		}
		// (the row "flyGlass": her panes see-through, section 7, sorted among the see-through things as her airscrews' discs
		// are; and the walls about them facing in, section 8, on her own ink)
		if (GlassInk && Near->Panes.Triangles.Num() > 0)
		{
			Mesh->CreateMeshSection(7, Near->Panes.Points, Near->Panes.Triangles, Near->Panes.Normals, TArray<FVector2D>(), Near->Panes.Colors, TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(7, GlassInk);
			Mesh->SetTranslucentSortPriority(ScrewSort());
			if (Near->Lining.Triangles.Num() > 0)
			{
				Mesh->CreateMeshSection(8, Near->Lining.Points, Near->Lining.Triangles, Near->Lining.Normals, TArray<FVector2D>(), Near->Lining.Colors, TArray<FProcMeshTangent>(), false);
				Mesh->SetMaterial(8, InkFor(Made->Shape, false));
			}
			Made->bGlass = true;
		}
		// (the row "flyGunsTurn": her gun positions, section 9 on, as modelled; TurnGuns turns them, this same frame)
		for (int32 K = 0; K < Near->Guns.Num() && !Made->bHull; ++K)
		{
			const AirParts::FShape::FPiece& Gun = Near->Guns[K];
			Mesh->CreateMeshSection(9 + K, Gun.Points, Gun.Triangles, Gun.Normals, AirParts::UvOf(Gun.Sheen, Gun.Points.Num()), Gun.Colors, TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(9 + K, InkFor(Made->Shape, false));
		}
		Made->bGuns = Near->Guns.Num() > 0;
		Made->GunsLaid.assign(static_cast<size_t>(Near->Guns.Num()), AirTurret::Laid());
		Made->bBay = Near->Doors.Num() == 2;
		Made->BayShown = 0.0;
		// (its airscrews, each a disc of its own on the aircraft at its hub, turned about its shaft as it flies)
		for (const AirParts::FShape::FScrewAt& Screw : Near->Screws)
		{
			UProceduralMeshComponent* Disc = NewObject<UProceduralMeshComponent>(this, MakeUniqueObjectName(this, UProceduralMeshComponent::StaticClass(), *FString::Printf(TEXT("AirScrew_%d"), Key)));
			Disc->SetupAttachment(Mesh);
			Disc->SetMobility(EComponentMobility::Movable);
			Disc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Disc->SetCastShadow(false);
			Disc->bUseAsyncCooking = false;
			Disc->RegisterComponent();
			Disc->SetRelativeLocation(Screw.Hub);
			TArray<FVector> Points, Normals;
			TArray<int32> Triangles;
			TArray<FColor> Colours;
			// (the row "flyPropSpin": its stronger smear, sorted against the clouds as the air fight's effects are)
			const bool bSmear = State && State->PropSpinOn == 1;
			// (the row "flyPropSoft": a see-through grey blur with faint arcs behind its blades in place of either disc)
			const bool bSoft = State && State->PropSoftOn == 1;
			// (the row "flyPropFilm": the disc as film shows it, in place of any of these, its tips' paint a ring in it
			// where the file paints them; Battle/AirLooks.h's MakeFilmDisc)
			const bool bFilm = PropFilmOn();
			const unsigned char FilmTip[3] = { Screw.Tip.R, Screw.Tip.G, Screw.Tip.B };
			// (the row "flyPropOverCloud" as well: the same disc taking the share of the light behind it that reads over a
			// bright cloud deck; Battle/AirLooks.h's MakeCloudDisc)
			if (bFilm && PropCloudOn())
			{
				AirParts::LayDisc(AirLooks::MakeCloudDisc(Screw.Radius, Screw.Blades, Screw.Tip.A > 0 ? FilmTip : nullptr, State->PropFilmStrength, CloudLawOf(*State)), FVector::ZeroVector, Points, Triangles, Normals, Colours);
			}
			else if (bFilm)
			{
				AirParts::LayDisc(AirLooks::MakeFilmDisc(Screw.Radius, Screw.Blades, Screw.Tip.A > 0 ? FilmTip : nullptr, State->PropFilmStrength), FVector::ZeroVector, Points, Triangles, Normals, Colours);
			}
			else if (bSoft)
			{
				AirParts::LayDisc(AirLooks::MakeSoftDisc(Screw.Radius, Screw.Blades), FVector::ZeroVector, Points, Triangles, Normals, Colours);
			}
			else
			{
				AirParts::DiscOf(Screw.Radius, Screw.Blades, Points, Triangles, Normals, Colours, bSmear);
			}
			// (the row "flyPropBlur": its tips' paint a faint arc behind each blade, laid over the disc, turning with it;
			// close to only, the far copies' disc is grey. Sorted as "flyPropSpin"'s, either row on. Not over the film disc,
			// which has its tips' ring.)
			const bool bTips = State && State->PropBlurOn == 1 && Screw.Tip.A > 0;
			if (bTips && !bFilm)
			{
				const unsigned char Tip[3] = { Screw.Tip.R, Screw.Tip.G, Screw.Tip.B };
				AirParts::LayDisc(AirScrew::MakeTipArcs(Screw.Radius, Screw.Blades, Tip), FVector::ZeroVector, Points, Triangles, Normals, Colours);
			}
			Disc->CreateMeshSection(0, Points, Triangles, Normals, TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>(), false);
			Disc->SetMaterial(0, DiscInk);
			if (bSmear || bSoft || bFilm || (State && State->PropBlurOn == 1))
			{
				Disc->SetTranslucentSortPriority(ScrewSort());
			}
			// (and its blades standing still, shown in place of the turning disc once its engine is dead and feathered)
			Points.Reset();
			Normals.Reset();
			Triangles.Reset();
			Colours.Reset();
			AirParts::StoppedScrew(Screw, bFilm, Points, Triangles, Normals, Colours);
			Disc->CreateMeshSection(1, Points, Triangles, Normals, TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>(), false);
			Disc->SetMaterial(1, PlainInk);
			Disc->SetMeshSectionVisible(1, false);
			Made->Discs.Add(Disc);
		}
	}
	Mesh->SetMeshSectionVisible(0, !bNear);
	Mesh->SetMeshSectionVisible(1, bNear);
	if (Made->bBay)
	{
		Mesh->SetMeshSectionVisible(2, bNear);
		Mesh->SetMeshSectionVisible(3, bNear);
		if (Mesh->GetNumSections() > 4)
		{
			Mesh->SetMeshSectionVisible(4, bNear && !Made->bBombsGone);
		}
	}
	// (the row "flyGlass": her panes and their lining with her near shape; her far one's glass is painted)
	if (Made->bGlass)
	{
		Mesh->SetMeshSectionVisible(7, bNear);
		if (Mesh->GetNumSections() > 8)
		{
			Mesh->SetMeshSectionVisible(8, bNear);
		}
	}
	// (the row "flyGunsTurn": her guns with her near shape; coming near, they are where their gunners have them at once)
	if (Made->bGuns)
	{
		for (int32 K = 9; K < Mesh->GetNumSections(); ++K)
		{
			Mesh->SetMeshSectionVisible(K, bNear);
		}
		Made->GunsAt = -1.0;
	}
	// (the row "flyBombLook": her hanging load hidden as she changes shape; Draw shows it, that same frame, when it is to
	// be seen)
	if (!Made->Hung.IsEmpty() && Mesh->GetNumSections() > 4)
	{
		Mesh->SetMeshSectionVisible(4, false);
		Made->bHungShown = false;
	}
	else if (Made->bHull && !Made->bBay && Mesh->GetNumSections() > 4)
	{
		// (a painted type's own, slung under it with that row off: gone with its near shape)
		Mesh->SetMeshSectionVisible(4, bNear);
	}
	Made->bNear = bNear;
	ShowDiscs(*Made, bNear);
}

void AAirBattle::TurnGuns(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const AirShow::PlaneOut& P, const FQuat& Attitude)
{
	const AirParts::FShape* Near = AirParts::Shapes().Find(Made.Shape);
	if (!Near || !State.IsValid() || Near->Guns.Num() == 0 || static_cast<int32>(Made.GunsLaid.size()) != Near->Guns.Num())
	{
		return;
	}
	const double Air = State->Show.AirNow();
	const double Step = Made.GunsAt < 0.0 ? 1.0 : Air - Made.GunsAt; // (over half a second: they stand there at once)
	Made.GunsAt = Air;
	if (P.bFalling)
	{
		return; // (nobody lays them: they stay as they were)
	}
	const size_t Many = Made.GunsLaid.size();
	const AirTurret::Vec Middle(-Near->Middle.X / UnitsPerMetre, -Near->Middle.Y / UnitsPerMetre, Near->Middle.Z / UnitsPerMetre);
	std::vector<const AirShow::PlaneOut::GunLine*> On(Many, nullptr);
	for (const AirShow::PlaneOut::GunLine& Line : P.GunLines)
	{
		// (two of the rules' guns on one the file has: the one that fires)
		const int Mount = AirTurret::MountAt(Near->GunLaw, Line.At, Middle, Near->Fit);
		if (Mount >= 0 && (!On[Mount] || (Line.bFiring && !On[Mount]->bFiring)))
		{
			On[Mount] = &Line;
		}
	}
	bool bPanes = false;
	for (size_t M = 0; M < Many; ++M)
	{
		const AirTurret::Mount& Mount = Near->GunLaw.Mounts[M];
		AirTurret::Laid& Laid = Made.GunsLaid[M];
		AirTurret::Step(Laid, Mount, On[M] ? &On[M]->Way : nullptr, Step);
		if (Laid.Due())
		{
			Laid.Drawn = Laid.Is;
			bPanes = true;
			const AirParts::FShape::FPiece& Gun = Near->Guns[static_cast<int32>(M)];
			const int32 LiftsFrom = Near->GunsFrom[static_cast<int32>(M)];
			FQuat Train, Whole;
			AirParts::GunTurns(Mount, Laid.Drawn, Train, Whole);
			if (Made.bHull)
			{
				// (the row "flyB17New": her own parts turned: the turret, and what lifts with its guns; a hand gun, all of it)
				const FString Part = AirParts::Wide(Mount.Name);
				HullTurn(Made, Part, Near->Middle, Gun.Pivot, LiftsFrom > 0 ? Train : Whole);
				HullTurn(Made, Part + TEXT(".guns"), Near->Middle, Gun.Pivot, Whole);
			}
			else
			{
				TArray<FVector> Points, Normals;
				Points.SetNum(Gun.Points.Num());
				Normals.SetNum(Gun.Normals.Num());
				for (int32 K = 0; K < Gun.Points.Num(); ++K)
				{
					const FQuat& Turn = K < LiftsFrom ? Train : Whole;
					Points[K] = Gun.Pivot + Turn.RotateVector(Gun.Points[K] - Gun.Pivot);
					Normals[K] = Turn.RotateVector(Gun.Normals[K]);
				}
				Mesh->UpdateMeshSection(9 + static_cast<int32>(M), Points, Normals, TArray<FVector2D>(), Gun.Colors, TArray<FProcMeshTangent>());
			}
		}
		// (where its muzzles are now, for its tracers: PlayEffects)
		if (On[M] && !Mount.Muzzles.empty())
		{
			for (int32 K = 0; K < On[M]->Of; ++K)
			{
				const AirTurret::Vec& Muzzle = Mount.Muzzles[FMath::Min(static_cast<size_t>(K), Mount.Muzzles.size() - 1)];
				const AirTurret::Vec Off = AirTurret::Turned(Mount, Laid.Drawn, Muzzle, true) - Muzzle;
				GunSwung.Add(On[M]->Key + K, Attitude.RotateVector(FVector(-Off.X, -Off.Y, Off.Z) * UnitsPerMetre * Near->Fit));
			}
		}
	}
	// (the row "flyGlass" as well: a turret's own panes, among the others in section 7)
	if (bPanes && Made.bGlass && Near->GunPanes.Num() > 0)
	{
		TArray<FVector> Points = Near->Panes.Points, Normals = Near->Panes.Normals;
		int32 Now = INDEX_NONE;
		FQuat Train, Whole;
		for (const AirParts::FShape::FGunPane& Pane : Near->GunPanes)
		{
			if (Pane.Mount != Now)
			{
				Now = Pane.Mount;
				AirParts::GunTurns(Near->GunLaw.Mounts[Now], Made.GunsLaid[Now].Drawn, Train, Whole);
			}
			const FQuat& Turn = Pane.bLifts ? Whole : Train;
			const FVector& Pivot = Near->Guns[Now].Pivot;
			Points[Pane.Point] = Pivot + Turn.RotateVector(Near->Panes.Points[Pane.Point] - Pivot);
			Normals[Pane.Point] = Turn.RotateVector(Near->Panes.Normals[Pane.Point]);
		}
		Mesh->UpdateMeshSection(7, Points, Normals, TArray<FVector2D>(), Near->Panes.Colors, TArray<FProcMeshTangent>());
	}
}

void AAirBattle::TakeDiscEngines(FPlaneMade& Made, const AirShow::Shape& Shape)
{
	// Each disc's engine (from 1, as the model's engine.N the flight core names its dead by): the engine whose place
	// across the span is nearest the disc's hub's (engine.1 the port outer; the shape's frame has its right hand toward
	// -Y). A single engine is engine 1.
	const double SpanUnits = FMath::Max(1.0, Made.Span * UnitsPerMetre);
	Made.DiscEngine.Init(1, Made.Discs.Num());
	Made.DiscStill.Init(false, Made.Discs.Num());
	for (int32 K = 0; K < Made.Discs.Num(); ++K)
	{
		const UProceduralMeshComponent* Disc = Made.Discs[K].Get();
		if (!Disc || Shape.Engines.size() < 2)
		{
			continue;
		}
		const double Across = -Disc->GetRelativeLocation().Y / SpanUnits;
		double Nearest = TNumericLimits<double>::Max();
		for (size_t N = 0; N < Shape.Engines.size(); ++N)
		{
			const double Off = FMath::Abs(Shape.Engines[N].Y / FMath::Max(1.0, Shape.Span) - Across);
			if (Off < Nearest)
			{
				Nearest = Off;
				Made.DiscEngine[K] = static_cast<int32>(N) + 1;
			}
		}
	}
}

void AAirBattle::ResortScrews()
{
	const int32 Order = ScrewSort();
	for (TPair<FString, FPlaneCopies>& Pair : PlaneCopies)
	{
		if (Pair.Value.bHaze && Pair.Value.Copies.IsValid())
		{
			Pair.Value.Copies->SetTranslucentSortPriority(Order);
		}
	}
	for (TPair<int32, FPlaneMade>& Pair : PlaneMade)
	{
		for (const TWeakObjectPtr<UProceduralMeshComponent>& Disc : Pair.Value.Discs)
		{
			if (Disc.IsValid())
			{
				Disc->SetTranslucentSortPriority(Order);
			}
		}
		HullSort(Pair.Value, Order); // (the row "flyB17New": her own glass the same)
		if (Pair.Value.bFarScrews || Pair.Value.bGlass) // (the row "flyGlass": her panes sorted the same)
		{
			if (TObjectPtr<UProceduralMeshComponent>* Mesh = Planes.Find(Pair.Key); Mesh && *Mesh)
			{
				(*Mesh)->SetTranslucentSortPriority(Order);
			}
		}
	}
}

void AAirBattle::FarScrews(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const AirShow::PlaneOut& P, bool bFar)
{
	// (the copies draw a far aircraft's airscrews as their haze; one on its own mesh draws them here, its far shape in
	// section 0 having none: each running screw's haze, section 5, and each feathered one's blades standing still, 6.
	// Near and never far yet, as most on their own meshes are each frame: nothing to make, show or hide.)
	if (!bFar && !Made.bFarScrews)
	{
		return;
	}
	const AirParts::FShape* Far = AirParts::Shapes().Find(Made.Shape + TEXT("|far"));
	if (!Mesh || !Far || Far->Screws.Num() == 0 || Far->StillBlades.Num() != Far->Screws.Num())
	{
		return;
	}
	int32 Still = 0;
	if (bFar && P.bFeathered && !P.DeadEngines.empty())
	{
		// (each screw's engine as TakeDiscEngines takes a disc's: the engine nearest it across the span)
		if (Made.FarEngine.Num() != Far->Screws.Num())
		{
			const AirShow::Shape Flown = AirShow::ShapeOf(P.Model, P.bFighter);
			const double SpanUnits = FMath::Max(1.0, Made.Span * UnitsPerMetre);
			Made.FarEngine.Init(1, Far->Screws.Num());
			for (int32 K = 0; K < Far->Screws.Num() && Flown.Engines.size() >= 2; ++K)
			{
				const double Across = -Far->Screws[K].Hub.Y / SpanUnits;
				double Nearest = TNumericLimits<double>::Max();
				for (size_t N = 0; N < Flown.Engines.size(); ++N)
				{
					const double Off = FMath::Abs(Flown.Engines[N].Y / FMath::Max(1.0, Flown.Span) - Across);
					if (Off < Nearest)
					{
						Nearest = Off;
						Made.FarEngine[K] = static_cast<int32>(N) + 1;
					}
				}
			}
		}
		for (int32 K = 0; K < Far->Screws.Num() && K < 31; ++K)
		{
			if (std::find(P.DeadEngines.begin(), P.DeadEngines.end(), Made.FarEngine[K]) != P.DeadEngines.end())
			{
				Still |= 1 << K;
			}
		}
	}
	if (bFar && (!Made.bFarScrews || Still != Made.FarStill))
	{
		TArray<FVector> Points, Normals;
		TArray<int32> Triangles;
		TArray<FColor> Colours;
		UMaterialInterface* Haze = ScrewHazeInk();
		for (int32 K = 0; K < Far->Screws.Num() && Haze; ++K)
		{
			if ((Still & (1 << K)) == 0)
			{
				AirParts::LayDisc(Far->bCloudVeil ? AirLooks::MakeCloudBlurDisc(Far->Screws[K].Radius, Far->Screws[K].Blades, Far->CloudVeil)
					: Far->bBlurDisc ? AirScrew::MakeBlurDisc(Far->Screws[K].Radius, Far->Screws[K].Blades) : AirScrew::MakeDisc(Far->Screws[K].Radius, Far->Screws[K].Blades, true),
					Far->Screws[K].Hub, Points, Triangles, Normals, Colours);
			}
		}
		if (Triangles.Num() > 0)
		{
			Mesh->CreateMeshSection(5, Points, Triangles, Normals, TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(5, Haze);
			Mesh->SetTranslucentSortPriority(ScrewSort());
		}
		else if (Mesh->GetNumSections() > 5)
		{
			Mesh->ClearMeshSection(5);
		}
		Points.Reset();
		Normals.Reset();
		Triangles.Reset();
		Colours.Reset();
		for (int32 K = 0; K < Far->Screws.Num(); ++K)
		{
			if ((Still & (1 << K)) != 0)
			{
				const AirParts::FShape::FPiece& Blades = Far->StillBlades[K];
				const int32 First = Points.Num();
				Points.Append(Blades.Points);
				Normals.Append(Blades.Normals);
				Colours.Append(Blades.Colors);
				for (const int32 T : Blades.Triangles)
				{
					Triangles.Add(First + T);
				}
			}
		}
		if (Triangles.Num() > 0)
		{
			Mesh->CreateMeshSection(6, Points, Triangles, Normals, TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(6, PlaneInk);
		}
		else if (Mesh->GetNumSections() > 6)
		{
			Mesh->ClearMeshSection(6);
		}
		Made.bFarScrews = true;
		Made.FarStill = Still;
		Made.bFarShown = !bFar;
	}
	// (shown or hidden only as it changes: each change sends the mesh to the graphics chip again)
	if (Made.bFarScrews && Made.bFarShown != bFar)
	{
		Made.bFarShown = bFar;
		for (int32 Section = 5; Section <= 6 && Section < Mesh->GetNumSections(); ++Section)
		{
			Mesh->SetMeshSectionVisible(Section, bFar);
		}
	}
}

void AAirBattle::ShowDiscs(FPlaneMade& Made, bool bShow)
{
	for (const TWeakObjectPtr<UProceduralMeshComponent>& Disc : Made.Discs)
	{
		if (Disc.IsValid() && Disc->IsVisible() != bShow)
		{
			Disc->SetVisibility(bShow);
		}
	}
	HullShow(Made, bShow); // (the row "flyB17New": her own meshes come and go with them)
}

const FAirTallySide* AAirBattle::TallyOfShape(const FString& Shape)
{
	AirParts::FShape* Found = AirParts::Shapes().Find(Shape);
	if (Found && !Found->bKillsRead)
	{
		Found->bKillsRead = true;
		// (a stand-in sized to the battle's span has its slots sized with it)
		if (!Found->Kind.IsEmpty())
		{
			AirParts::TakeTally(*Found, Found->Kind, Found->Middle, Found->Fit, UnitsPerMetre);
		}
	}
	return Found ? &Found->Kills : nullptr;
}

bool AAirBattle::ShapeFrameOf(const FString& Shape, FString& Kind, FVector& Middle, double& Fit) const
{
	const AirParts::FShape* Found = AirParts::Shapes().Find(Shape);
	if (!Found || Found->Kind.IsEmpty())
	{
		return false;
	}
	Kind = Found->Kind;
	Middle = Found->Middle;
	Fit = Found->Fit;
	return true;
}

bool AAirBattle::WingTipsOf(const FString& Shape, FVector& Port, FVector& Starboard) const
{
	const AirParts::FShape* Found = AirParts::Shapes().Find(Shape);
	if (!Found || Found->Points.IsEmpty())
	{
		return false;
	}
	double Least = 0.0, Most = 0.0;
	for (const FVector& Point : Found->Points)
	{
		Least = FMath::Min(Least, Point.Y);
		Most = FMath::Max(Most, Point.Y);
	}
	// (the middle of what lies in the last fiftieth of each wing: its tip's cap)
	FVector Sum[2] = { FVector::ZeroVector, FVector::ZeroVector };
	int32 Many[2] = { 0, 0 };
	for (const FVector& Point : Found->Points)
	{
		const int32 Side = Point.Y < 0.0 ? 0 : 1;
		if (Side == 0 ? Point.Y <= 0.98 * Least : Point.Y >= 0.98 * Most)
		{
			Sum[Side] += Point;
			++Many[Side];
		}
	}
	if (Many[0] == 0 || Many[1] == 0 || Most <= 0.0 || Least >= 0.0)
	{
		return false;
	}
	Port = Sum[0] / Many[0];
	Starboard = Sum[1] / Many[1];
	return true;
}

UStaticMesh* AAirBattle::PlaneStill(const FString& Shape, bool bLight)
{
	const FString Key = Shape + (bLight ? TEXT("|light") : TEXT("|far"));
	if (const TObjectPtr<UStaticMesh>* Have = PlaneStills.Find(Key))
	{
		return Have->Get();
	}
	const AirParts::FShape* From = bLight ? AirParts::LightOf(Shape) : AirParts::Shapes().Find(Key);
	// (the far one with its airscrews' haze, the row "flyPropSpin" on: ScrewHazeInk is null with it off)
	// (her own finish's ink for the far one, the rows flyB17Sheen and flyMustangMetal: InkFor; PlaneInk for every other)
	UStaticMesh* Made = From ? AirParts::StillOf(this, *From, bLight ? PlaneInk.Get() : InkFor(Shape, true), bLight ? nullptr : ScrewHazeInk()) : nullptr;
	// (null kept too: a shape with no mesh is drawn on its own mesh, and not tried again)
	PlaneStills.Add(Key, Made);
	return Made;
}

AAirBattle::FPlaneCopies* AAirBattle::CopiesFor(const FString& Key, bool bShadow, UStaticMesh* Mesh, UMaterialInterface* Ink, const TCHAR* Name, int32 Numbers)
{
	if (FPlaneCopies* Have = PlaneCopies.Find(Key); Have && Have->Copies.IsValid())
	{
		return Have;
	}
	if (!Mesh || (!Ink && !Name))
	{
		return nullptr;
	}
	FPlaneCopies& Group = PlaneCopies.FindOrAdd(Key);
	UInstancedStaticMeshComponent* Copies = NewObject<UInstancedStaticMeshComponent>(this, MakeUniqueObjectName(this, UInstancedStaticMeshComponent::StaticClass(), FName(Name ? Name : TEXT("AirPlaneCopies"))));
	Copies->SetupAttachment(Root);
	Copies->SetStaticMesh(Mesh);
	if (Ink)
	{
		Copies->SetMaterial(0, Ink);
	}
	if (Numbers > 0)
	{
		Copies->SetNumCustomDataFloats(Numbers);
	}
	Group.Numbers = Numbers;
	Group.Sent.Reset();
	// (a far shape's airscrews' haze, the row "flyPropSpin": its mesh's second section, on its own see-through ink,
	// sorted against the clouds as the air fight's effects are)
	if (Ink && Mesh->GetStaticMaterials().Num() > 1)
	{
		Copies->SetMaterial(1, Mesh->GetStaticMaterials()[1].MaterialInterface);
		Copies->SetTranslucentSortPriority(ScrewSort());
		Group.bHaze = true;
	}
	Copies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copies->SetCanEverAffectNavigation(false);
	// (a shadow within ShadowFarM, as the aircraft's own meshes; lit by the light thrown up from under the eye, too)
	Copies->SetCastShadow(bShadow);
	Copies->LightingChannels.bChannel1 = true;
	// (places removed off the end only, as the ground battle's crowds; each place's place a frame before kept, for the
	// motion: set before the component is registered, and never on a static one, which the engine forbids)
	Copies->SetRemoveSwap();
	Copies->SetMobility(EComponentMobility::Movable);
	Copies->SetHasPerInstancePrevTransforms(true);
	Copies->SetVisibility(false);
	Copies->RegisterComponent();
	PlaneKeep.Add(Copies);
	Group.Copies = Copies;
	return &Group;
}

void AAirBattle::OffOwnMesh(int32 Key, UProceduralMeshComponent* Mesh, FPlaneMade& Made)
{
	PlaneNear(Key, Mesh, false);
	Mesh->SetVisibility(false);
	ShowDiscs(Made, false);
	if (Made.StrikeSkin.IsValid())
	{
		Made.StrikeSkin->SetVisibility(false); // (the row "flyHitSkin": her strikes go with her own mesh)
	}
}

AAirBattle::FPlaneCopies* AAirBattle::BombCopies(bool bTorpedo)
{
	TObjectPtr<UStaticMesh>& Still = bTorpedo ? TorpedoStill : BombStill;
	if (!Still)
	{
		// (the rod each was laid as: 2 m by 0.4 for a bomb, 5.5 m by 0.56 for a torpedo, six sides, in its casing)
		const double U = UnitsPerMetre;
		const double Long = (bTorpedo ? 5.5 : 2.0) * U;
		FMiniatureMesh Made;
		Made.Rod(FVector(-Long * 0.5, 0.0, 0.0), FVector(Long * 0.5, 0.0, 0.0), (bTorpedo ? 0.28 : 0.2) * U, AirParts::Casing, 6);
		AirParts::FShape Shape;
		Shape.Points = Made.Vertices;
		Shape.Triangles = Made.Triangles;
		Shape.Normals = Made.Normals;
		Shape.Colors = Made.Colors;
		Still = AirParts::StillOf(this, Shape, PlainInk);
		if (!Still)
		{
			return nullptr;
		}
	}
	return CopiesFor(bTorpedo ? TEXT("torpedo") : TEXT("bomb"), false, Still, PlainInk);
}

AAirBattle::FPlaneCopies* AAirBattle::BombCopiesOf(int32 Sort, bool bLighter)
{
	const std::vector<AirBombs::Kind>& Every = AirBombs::Kinds();
	if (Sort < 0 || Sort >= static_cast<int32>(Every.size()))
	{
		return nullptr;
	}
	const AirBombs::Kind& Real = Every[Sort];
	const FString CopyKey = FString::Printf(TEXT("bomb|%s|%s"), *AirParts::Wide(Real.Is.Name), bLighter ? TEXT("far") : TEXT("near"));
	const TObjectPtr<UStaticMesh>* Kept = PlaneStills.Find(CopyKey);
	if (!Kept)
	{
		// (Battle/AirBombs.h's shape, metres about the bomb's middle with its nose along +X and its lugs up: its points,
		// facings and paints as they stand, each triangle put the way round the engine draws by its corners' facings)
		const AirBombs::Shape& From = bLighter ? Real.Far : Real.Near;
		const double PerMetre = UnitsPerMetre;
		FMiniatureMesh Laid;
		const int32 Count = From.Count();
		for (int32 Point = 0; Point < Count; ++Point)
		{
			Laid.Add(FVector(From.Points[3 * Point], From.Points[3 * Point + 1], From.Points[3 * Point + 2]) * PerMetre,
				FVector(From.Facings[3 * Point], From.Facings[3 * Point + 1], From.Facings[3 * Point + 2]),
				FColor(From.Paints[Point].R, From.Paints[Point].G, From.Paints[Point].B, 255));
		}
		const int32 Corners = static_cast<int32>(From.Triangles.size());
		for (int32 Corner = 0; Corner + 2 < Corners; Corner += 3)
		{
			const int32 A = From.Triangles[Corner], B = From.Triangles[Corner + 1], C = From.Triangles[Corner + 2];
			if (A < 0 || B < 0 || C < 0 || A >= Count || B >= Count || C >= Count)
			{
				continue;
			}
			Laid.Face(A, B, C, Laid.Normals[A] + Laid.Normals[B] + Laid.Normals[C]);
		}
		AirParts::FShape Cast;
		Cast.Points = Laid.Vertices;
		Cast.Triangles = Laid.Triangles;
		Cast.Normals = Laid.Normals;
		Cast.Colors = Laid.Colors;
		// (null kept where none can be made, as an aircraft's: asked for once)
		Kept = &PlaneStills.Add(CopyKey, AirParts::StillOf(this, Cast, PlainInk));
	}
	UStaticMesh* Mesh = Kept->Get();
	return Mesh ? CopiesFor(CopyKey, false, Mesh, PlainInk) : nullptr;
}

void AAirBattle::SendCopies()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_SendCopies);
	THEATER_SPEED_SCOPE(AirCopies);
	CopiesMeshes = 0;
	for (TPair<FString, FPlaneCopies>& Pair : PlaneCopies)
	{
		FPlaneCopies& Group = Pair.Value;
		UInstancedStaticMeshComponent* Copies = Group.Copies.Get();
		const int32 Want = Group.At.Num();
		if (Copies)
		{
			// (as many places as aircraft: the last ones removed, last first, or new ones added at the end, which the
			// engine gives their place now as their place a frame before; then every place sent with where its aircraft
			// is and where it was, whichever place it had the frame before)
			const int32 Have = Copies->GetInstanceCount();
			if (Have > Want)
			{
				TArray<int32> Gone;
				Gone.Reserve(Have - Want);
				for (int32 Slot = Have - 1; Slot >= Want; --Slot)
				{
					Gone.Add(Slot);
				}
				Copies->RemoveInstances(Gone, true);
			}
			else if (Have < Want)
			{
				const TArray<FTransform> Added(Group.At.GetData() + Have, Want - Have);
				Copies->AddInstances(Added, false, false);
			}
			if (Want > 0)
			{
				Copies->BatchUpdateInstancesTransforms(0, Group.At, Group.Before, false, false, false);
				// (the row "flyFarPaint": what is each aircraft's own, where another took the place)
				if (Group.Numbers > 0 && Group.Own.Num() == Want * Group.Numbers)
				{
					const int32 Known = FMath::Min(Have, Group.Sent.Num());
					for (int32 Slot = 0; Slot < Want; ++Slot)
					{
						if (Slot >= Known || Group.Sent[Slot] != Group.Keys[Slot])
						{
							Copies->SetCustomData(Slot, TArrayView<const float>(Group.Own.GetData() + Slot * Group.Numbers, Group.Numbers), false);
						}
					}
				}
				Copies->MarkRenderInstancesDirty();
				++CopiesMeshes;
			}
			if (Copies->IsVisible() != (Want > 0))
			{
				Copies->SetVisibility(Want > 0);
			}
		}
		if (Group.Numbers > 0)
		{
			Group.Sent = Group.Keys;
			Group.Own.Reset();
		}
		Group.Keys.Reset();
		Group.At.Reset();
		Group.Before.Reset();
	}
}

// ---- (1.5.1) The opening held ----------------------------------------------------------------------------------
// The Mac's cold Rhineland raids of 24 November (build 3e098f1f; p1 twice in one run, p2 with the sky captured at every
// step, p4 with no capture at all): every raid, the draw thread took 0.6 to 1.1 s a frame for the two frames after the
// press while the game thread idled, the flyover running and the aircraft jumping through them; the first raid of a run
// stalled once more (0.7 to 1.2 s) as the land's picture first went down, and the game thread 258 ms as the defending
// fighters' model was first built mid-flight. The sky light's capture was not it (p4). So the raid now opens behind a
// black frame with its title, the clock held, while the scene just made is drawn and taken in, with a sheet of each
// kind first drawn later set before the eye and every aircraft model of the raid made; the black lifts when the frames
// come quick again, and the flyover begins from its first second.

bool AAirBattle::NoCurtain()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterAirNoCurtain"));
	return bAsked;
}

void AAirBattle::WarmUp()
{
	FAirBattleState& S = *State;
	S.bWarming = true;
	S.Curtain = 1.0;
	WarmBegan = -1.0;
	WarmQuick = 0;
	WarmFrames = 0;
	WarmSlowest = 0.0;
	bWarmShapes = false;
	// A sheet of each kind the raid first draws only later, its shaders made ready under the black: the land's paint
	// (LayLand's sheets, once they are painted; the stall that came as they went down was the paint's own loops
	// crowding the render thread's jobs, now on threads of their own: Battle/AirBands.h),
	// and an aircraft on its own mesh (PlaneMesh: those near the eye, first seen at the flyover's later shots). Each as
	// its own kind is made, the same material, the same points' parts and the same shadow; set before the eye each frame
	// while the black holds (WarmTick), and taken down with it (WarmDone).
	auto Quad = [this](const TCHAR* Name, UMaterialInterface* Ink, bool bUv, bool bPlane)
	{
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, MakeUniqueObjectName(this, UProceduralMeshComponent::StaticClass(), FName(Name)));
		Mesh->SetupAttachment(Root);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (bPlane)
		{
			Mesh->SetMobility(EComponentMobility::Movable);
			Mesh->SetCastShadow(true);
			Mesh->LightingChannels.bChannel1 = true;
			Mesh->bUseAsyncCooking = false;
		}
		else
		{
			Mesh->SetCastShadow(false);
		}
		Mesh->RegisterComponent();
		const double Half = 3.0 * UnitsPerMetre;
		const TArray<FVector> Points = { FVector(0.0, -Half, -Half), FVector(0.0, Half, -Half), FVector(0.0, Half, Half), FVector(0.0, -Half, Half) };
		// (both faces, so that it shows whichever way it is turned)
		const TArray<int32> Triangles = { 0, 1, 2, 0, 2, 3, 0, 2, 1, 0, 3, 2 };
		TArray<FVector> Normals;
		Normals.Init(bPlane ? FVector::ForwardVector : FVector::UpVector, Points.Num());
		TArray<FColor> Colours;
		Colours.Init(FColor::White, Points.Num());
		TArray<FVector2D> Uv;
		if (bUv)
		{
			Uv = { FVector2D(0.0, 1.0), FVector2D(1.0, 1.0), FVector2D(1.0, 0.0), FVector2D(0.0, 0.0) };
		}
		Mesh->CreateMeshSection(0, Points, Triangles, Normals, Uv, Colours, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, Ink);
		WarmShelf.Add(Mesh);
	};
	if (LandMade.IsValid())
	{
		UMaterialInterface* Cloth = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Flag.M_Flag"));
		TArray<FColor> White;
		White.Init(FColor::White, 16);
		UTexture2D* Plain = Cloth ? CampaignTextures::Create(4, 4, White, true, false, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("AirWarmPicture"))) : nullptr;
		if (Plain)
		{
			// (LayLand's InkOf, as it is)
			UMaterialInstanceDynamic* Ink = UMaterialInstanceDynamic::Create(Cloth, this);
			Ink->SetTextureParameterValue(TEXT("Flag"), Plain);
			Ink->SetScalarParameterValue(TEXT("Glow"), 0.0f);
			Ink->SetScalarParameterValue(TEXT("Fade"), 0.0f);
			Ink->SetScalarParameterValue(TEXT("Drain"), 0.0f);
			Ink->SetScalarParameterValue(TEXT("Veiled"), 0.0f);
			Ink->SetScalarParameterValue(TEXT("Roughness"), 0.92f);
			WarmKeep.Add(Plain);
			WarmKeep.Add(Ink);
			Quad(TEXT("AirWarmLand"), Ink, true, false);
			if (State->bSharpTown)
			{
				UMaterialInstanceDynamic* Town = TownInkOf(Plain);
				WarmKeep.Add(Town);
				Quad(TEXT("AirWarmTown"), Town, true, false);
			}
		}
	}
	if (PlaneInk)
	{
		Quad(TEXT("AirWarmPlane"), PlaneInk.Get(), false, true);
	}
	// (the rows flyB17Sheen and flyMustangMetal: M_AirPaint's shaders made before the eye meets her; null with them off)
	if (SheenInk)
	{
		Quad(TEXT("AirWarmSheen"), SheenInk.Get(), true, true);
	}
	if (BareInk)
	{
		Quad(TEXT("AirWarmBare"), BareInk.Get(), true, true);
	}
	// (the row flyGlass: the panes' shader the same; null with it off)
	if (GlassInk)
	{
		Quad(TEXT("AirWarmGlass"), GlassInk.Get(), false, true);
	}
	// (the row flyB17New: her painted skin's, her laid paint's and her glass's the same; none with it off)
	for (int32 K = 0; K < HullInks.Num(); K += 2)
	{
		Quad(TEXT("AirWarmHull"), HullInks[K].Get(), K + 1 < HullInks.Num(), true);
	}
	// (any other painted aircraft's, the same three shaders: only where the new B-17 has not just had them made)
	if (State->PlaneSkinsOn == 1 && SkinPane && HullInks.Num() == 0)
	{
		for (const TCHAR* Name : { TEXT("M_AirHull"), TEXT("M_AirHullInk") })
		{
			if (UMaterialInstanceDynamic* Ink = HullInkOf(Name, TEXT("HullEdition"), AirHull::Edition))
			{
				WarmKeep.Add(Ink);
				Quad(TEXT("AirWarmSkin"), Ink, true, true);
			}
		}
		Quad(TEXT("AirWarmSkin"), SkinPane.Get(), false, true);
	}
}

/** Every aircraft this battle is known to fly as it opens: the groups', a recording's to its end, and the place's main models of
 * both sides ("<nat>:ftr", "<nat>:bmr"). One name may come more than once. */
static void EachModel(const FAirBattleState& S, TFunctionRef<void(const std::string& Model, const std::string& Nation, bool bFighter, bool bTorpedo)> Tell)
{
	for (const auto& Pair : S.Show.Groups())
	{
		Tell(Pair.second.Model, Pair.second.Nation, Pair.second.bFighter, !Pair.second.bFighter && Pair.second.Strike == "torpedo");
	}
	if (S.bReplay)
	{
		std::set<std::string> Told; // (a recording has thousands of views of the same few groups)
		for (const AirFeed::Frame& View : S.Recording.Views)
		{
			for (const AirShow::Group& Each : View.Groups)
			{
				const bool bTorpedo = !Each.bFighter && Each.Strike == "torpedo";
				if (Told.insert(Each.Model + "|" + Each.Nation + (bTorpedo ? "|t" : "")).second)
				{
					Tell(Each.Model, Each.Nation, Each.bFighter, bTorpedo);
				}
			}
		}
	}
	for (const auto& Pair : S.Board.Models)
	{
		const size_t Colon = Pair.first.find(':');
		if (Colon != std::string::npos)
		{
			Tell(Pair.second, Pair.first.substr(0, Colon), Pair.first.compare(Colon + 1, std::string::npos, "ftr") == 0, false);
		}
	}
}

bool AAirBattle::HullFlies() const
{
	bool bFlies = false;
	if (State && State->B17NewOn == 1)
	{
		EachModel(*State, [this, &bFlies](const std::string& Model, const std::string&, bool, bool)
		{
			bFlies = bFlies || FileFor(AirParts::Wide(Model)) == AirParts::HullKind;
		});
	}
	return bFlies;
}

void AAirBattle::ReadModels()
{
	// (The Mac's raids of 24 December: 1.3 to 1.9 s of the opening's black were model files being read on the game's thread one
	// after another, each once for its far form and once more for its near one. The same names as WarmShapes goes by, taken
	// from the groups the battle opens with, since no aircraft stands yet. What is missed is read when it is asked for.)
	static const bool bReadLate = FParse::Param(FCommandLine::Get(), TEXT("TheaterAirReadLate"));
	if (bReadLate || !State)
	{
		return;
	}
	const bool bPlanesFine = State->PlanesFineOn == 1;
	TArray<FString> Plain, Torpedo;
	EachModel(*State, [this, bPlanesFine, &Plain, &Torpedo](const std::string& Model, const std::string& Nation, bool bFighter, bool bTorpedo)
	{
		if (Model.empty())
		{
			return;
		}
		// (the row ownmachines: a country's plain fighter or bomber is a type it had, as in ModelFor)
		const std::string OwnMachine = AirShow::OwnMachineOf(Model, Nation);
		FString File = FileFor(AirParts::Wide(OwnMachine.empty() ? Model : OwnMachine));
		if (!FMiniatureMesh::HasFile(File))
		{
			File = bFighter ? TEXT("Fighter") : bPlanesFine ? TEXT("BomberFine") : TEXT("Bomber"); // (ModelFor's stand-ins)
		}
		Plain.AddUnique(File); // (a torpedo aircraft's too: ModelFor looks at the plain one first)
		if (bTorpedo)
		{
			Torpedo.AddUnique(File);
		}
	});
	const int32 Many = FMiniatureMesh::ReadTogether(Plain) + FMiniatureMesh::ReadTogether(Torpedo, true);
	if (Many > 0)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: %d aircraft model files read at once on other threads while the battle opens (-TheaterAirReadLate: each in the frame that asks, as before)."), Many);
	}
}

void AAirBattle::WarmShapes()
{
	bWarmShapes = true;
	if (HullFlies())
	{
		HullReady(); // (the row "flyB17New": her meshes, under the black; nothing with it off, or where no B-17 is in the raid)
	}
	const FAirBattleState& S = *State;
	const double Began = FPlatformTime::Seconds();
	TSet<FString> Done;
	const int32 Before = AirParts::Shapes().Num();
	auto Ready = [&](const FString& Model, const FString& Nation, bool bFighter, double Span, bool bTorpedo, bool bTriangle, int32 Own)
	{
		const FString ShapeKey = ShapeFor(Model, Nation, bFighter, Span, bTorpedo, bTriangle, Own);
		if (Done.Contains(ShapeKey))
		{
			return;
		}
		Done.Add(ShapeKey);
		// (and its copies' meshes, far and light, as Draw asks for them: PlaneStill keeps them for the raid)
		// (the row "flyFarPaint": one painted past 300 m has no light shape; her far one is drawn until her paint there is laid)
		const bool bFarPainted = FarPaint(ShapeKey).IsValid();
		if (AirParts::Shapes().Contains(ShapeKey + TEXT("|far")))
		{
			PlaneStill(ShapeKey, false);
			if (!bFarPainted)
			{
				PlaneStill(ShapeKey, true);
			}
		}
		HullPaint(ShapeKey); // (the row "flyB17New": her marks laid on her skin, aside; nothing for any other shape)
		SkinPaint(ShapeKey); // (and any other painted aircraft's; nothing for one that is not)
	};
	for (const AirShow::PlaneOut& P : S.Show.Planes())
	{
		const auto Flown = S.Show.Groups().find(P.Group);
		const bool bTorpedo = !P.bFighter && Flown != S.Show.Groups().end() && Flown->second.Strike == "torpedo";
		Ready(AirParts::Wide(P.Model), AirParts::Wide(P.Nation), P.bFighter, P.Span, bTorpedo, HullTriangle(P), AirGrit::OwnOf(P.Key, S.PlaneGritOwns));
	}
	// (the row "flyBombLook": the meshes of the bombs and torpedoes this raid's bombers carry, fine and lighter, so the
	// first stick to leave makes none in flight)
	if (S.BombLookOn == 1 || (S.BombLookOn < 0 && FLandLive::RuleNow(TEXT("flyBombLook"))))
	{
		TSet<int32> BombsReady;
		for (const AirShow::PlaneOut& P : S.Show.Planes())
		{
			if (P.bFighter)
			{
				continue;
			}
			const auto Flown = S.Show.Groups().find(P.Group);
			const bool bTorpedo = Flown != S.Show.Groups().end() && Flown->second.Strike == "torpedo";
			const int32 Carried = AirBombs::LoadFor(AirParts::DrawnAs(P.Model), P.Nation, bTorpedo).Sort;
			if (Carried >= 0 && !BombsReady.Contains(Carried))
			{
				BombsReady.Add(Carried);
				BombCopiesOf(Carried, false);
				BombCopiesOf(Carried, true);
			}
		}
	}
	// The place's main models of both sides, as the board names them ("<nat>:ftr", "<nat>:bmr"): a side's fighters
	// that are not yet in the air (the Bf 109s over the Rhineland, first seen 18 s in) are made here too. A stand-in is
	// made to its group's own span when it first shows, as before.
	for (const auto& Pair : S.Board.Models)
	{
		FString Nat, Kind;
		if (Pair.second.empty() || !AirParts::Wide(Pair.first).Split(TEXT(":"), &Nat, &Kind))
		{
			continue;
		}
		const bool bFighter = Kind == TEXT("ftr");
		const FString Model = AirParts::Wide(Pair.second);
		const FString Name = ModelFor(Model, Nat, bFighter);
		if (Name.StartsWith(TEXT("Fighter:")) || Name.StartsWith(TEXT("Bomber:")) || Name.StartsWith(TEXT("BomberFine:")))
		{
			continue;
		}
		// (in every share of the dirt its aircraft may fly with, the row flyPlaneGrit: which of them come up is not known
		// yet. Off, or an aircraft the row leaves alone, every share is the one shape and it is made once)
		for (int32 Own = 0; Own < S.PlaneGritOwns; ++Own)
		{
			Ready(Model, Nat, bFighter, 12.0, false, false, Own);
		}
	}
	SkinsReady(); // (and the meshes of the raid's painted types; nothing with them off)
	HullTearReady(); // (the row "flyTornOff": the new B-17's parts, last, as they are still being filled; nothing with it off)
	UE_LOG(LogTheater, Display, TEXT("Air battle: the raid's %d aircraft shapes made ready under the opening's black (%d near and far shapes new this run), with their copies' meshes, in %.0f ms."),
		Done.Num(), AirParts::Shapes().Num() - Before, 1000.0 * (FPlatformTime::Seconds() - Began));
}

void AAirBattle::WarmTick(float DeltaSeconds)
{
	const double Now = FPlatformTime::Seconds();
	if (WarmBegan < 0.0)
	{
		WarmBegan = Now;
	}
	++WarmFrames;
	// (the frame just ended as the speed log reads it; the draw thread's time is its last frame's, which holds the black
	// a frame longer at most)
	const double FrameMs = 1000.0 * static_cast<double>(DeltaSeconds);
	const double GameMs = FPlatformTime::ToMilliseconds(GGameThreadTime);
	const double DrawMs = FPlatformTime::ToMilliseconds(GRenderThreadTime);
	WarmSlowest = FMath::Max(WarmSlowest, FMath::Max3(FrameMs, GameMs, DrawMs));
	const bool bQuick = FrameMs < AirParts::WarmQuickMs && GameMs < AirParts::WarmQuickMs && DrawMs < AirParts::WarmQuickMs;
	WarmQuick = bQuick ? WarmQuick + 1 : 0;
	if (Eye)
	{
		// (60 m before the eye, side by side, turned to it)
		const FVector At = Eye->GetActorLocation();
		const FVector Ahead = Eye->GetActorForwardVector();
		const FVector Right = Eye->GetActorRightVector();
		for (int32 K = 0; K < WarmShelf.Num(); ++K)
		{
			if (UProceduralMeshComponent* Mesh = WarmShelf[K].Get())
			{
				const double Across = (K - 0.5 * (WarmShelf.Num() - 1)) * 8.0 * UnitsPerMetre;
				Mesh->SetWorldLocationAndRotation(At + Ahead * (60.0 * UnitsPerMetre) + Right * Across, Eye->GetActorRotation());
			}
		}
	}
	const double Held = Now - WarmBegan;
	if (Held >= AirParts::WarmMost)
	{
		WarmDone(TEXT("held its longest"));
	}
	else if (WarmQuick >= AirParts::WarmQuickWanted && Held >= AirParts::WarmLeast)
	{
		WarmDone(TEXT("the frames quick again"));
	}
}

void AAirBattle::WarmDone(const TCHAR* Why)
{
	if (!State.IsValid() || !State->bWarming)
	{
		return;
	}
	State->bWarming = false;
	AirBands::Hurry(false);
	for (const TObjectPtr<UProceduralMeshComponent>& Mesh : WarmShelf)
	{
		if (Mesh)
		{
			Mesh->DestroyComponent();
		}
	}
	WarmShelf.Empty();
	WarmKeep.Empty();
	UE_LOG(LogTheater, Display, TEXT("Air battle: the opening held %.2f s behind its black frame (%d frames, the slowest %.0f ms; %s); the flyover begins. (-TheaterAirNoCurtain: the old opening)"),
		WarmBegan >= 0.0 ? FPlatformTime::Seconds() - WarmBegan : 0.0, WarmFrames, WarmSlowest, Why);
}

void AAirBattle::Draw(double Real)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_Draw);
	THEATER_SPEED_SCOPE(AirDraw);
	FAirBattleState& S = *State;
	HullTick(); // (the row "flyB17New": paint laid aside made a mesh, one a frame; nothing with it off)
	SkinTick(); // (and any other painted aircraft's)
	FarTick(); // (the row "flyFarPaint": and both past 300 m)
	WreckTick(); // (the row "flyRealWreck": pieces no longer told of taken down; nothing with it off)
	// Every aircraft where the flight core has it: its nose along its path, banked into its turn. The models are built
	// nose toward -X with the right hand at -Y, so each is turned half round before its heading, climb and bank.
	const FQuat HalfRound = FRotator(0.0, 180.0, 0.0).Quaternion();
	const double U = UnitsPerMetre;
	const FVector EyeAt = Eye ? Eye->GetActorLocation() : FVector::ZeroVector;
	// AS1: past the near shape, each aircraft a copy in its shape's instanced mesh (PlaneCopies), its light shape past
	// LightFromM through the battle's own 55 degree lens (a narrower lens, enlarging, moves it out as far as it enlarges).
	static const bool bCopiesOn = []
	{
		int32 On = 1;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterPlaneCopies="), On);
		UE_LOG(LogTheater, Display, TEXT("Air battle: aircraft past their near shape drawn as copies, one mesh a shape (AS1): %s."), On != 0 ? TEXT("on") : TEXT("off, each on its own mesh"));
		return On != 0;
	}();
	static const double LightFromM = []
	{
		double Metres = AirLight::LightFromM;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterPlaneLightM="), Metres);
		Metres = FMath::Clamp(Metres, 0.0, 1.0e6);
		UE_LOG(LogTheater, Display, TEXT("Air battle: the copies' light shapes past %.0f m through the battle's 55 degree lens."), Metres);
		return Metres;
	}();
	const double Lens = Eye && Eye->GetCameraComponent() ? FMath::Clamp(static_cast<double>(Eye->GetCameraComponent()->FieldOfView), 5.0, 120.0) : 55.0;
	const double Enlarged = FMath::Tan(FMath::DegreesToRadians(55.0 * 0.5)) / FMath::Tan(FMath::DegreesToRadians(Lens * 0.5));
	// (a film shot's long lens: the new B-17 and the painted bombers in full from as far as they look near, letters and all)
	static const bool bNearByLens = []
	{
		const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("TheaterAirNoNearLens"));
		UE_LOG(LogTheater, Display, TEXT("Air battle: a bomber drawn close to by how near she looks through a long lens, up to %.1f times as far: %s."), AirNearest::LensMost, bOff ? TEXT("off (-TheaterAirNoNearLens)") : TEXT("on"));
		return !bOff;
	}();
	NearLens = bNearByLens ? Enlarged : 1.0;
	// (the row "flyBombLook": a falling bomb's fine shape within this of the eye through the battle's 55 degree lens, a
	// narrower lens carrying it as much farther as it enlarges; its lighter shape past it. Development only:
	// -TheaterAirBombNearM=<metres>)
	static const double BombNearM = []
	{
		double Metres = 150.0;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterAirBombNearM="), Metres);
		return FMath::Clamp(Metres, 0.0, 1.0e5);
	}();
	CopiesDrawn = 0;
	GunSwung.Reset(); // (the row "flyGunsTurn": this frame's, TurnGuns; empty with it off)
	TSet<int32> Seen;
	// Contrails (the row flyVapour; the effects kit's VapourMove): this frame's trailing aircraft, from this frame alone.
	// (the row "flyGrandTrails": those are ribbons of their own, AirBattleVapour.cpp, and the kit is told of none)
	const bool bVapourDraw = S.VapourOn == 1 && S.GrandTrailsOn != 1 && Effects;
	const float VapourCover = bVapourDraw ? static_cast<float>(S.Sky.Sky.CoverLaid()) : 0.0f;
	TArray<FVector> VapourLive;
	if (bVapourDraw)
	{
		S.VapourWas.swap(S.VapourKeys);
		S.VapourKeys.clear();
	}
	// (the row "flyClimbShot": the defence's squadron in the flyover's climbing shot drawn with the rest, staged, never
	// the rules': AirDesk::Flyover::Climbers, keys from ClimbKey; hidden again with the shot, as any aircraft not drawn is.
	// The aircraft copied only while that shot runs; off, the flight core's own list, as it was)
	std::vector<AirShow::PlaneOut> WithClimb;
	if (S.bClimbShot && S.bFlying && S.GlideT < 0.0 && S.Fly.Climbing())
	{
		const std::vector<AirShow::PlaneOut> Climbers = S.Fly.Climbers(S.FlyT);
		if (!Climbers.empty())
		{
			WithClimb = S.Show.Planes();
			WithClimb.insert(WithClimb.end(), Climbers.begin(), Climbers.end());
		}
	}
	HomeDrawn(WithClimb); // (the row "flyHomeField": the field's other fighters, while it is shown; else nothing)
	const std::vector<AirShow::PlaneOut>& Drawn = WithClimb.empty() ? S.Show.Planes() : WithClimb;
	const bool bNoField = S.Board.StageKey == "sea"; // (item 215: land fighters wait on a far shore that is not drawn, so nor are they)
	NearRoomFor(Drawn, EyeAt);
	for (const AirShow::PlaneOut& P : Drawn)
	{
		Seen.Add(P.Key);
		// (laid each frame, so an aircraft's nation is always this battle's: the pre-check on round 16)
		GunNations.Add(P.Key, AirParts::KitNation(P.Nation));
		// Its contrail, with the row flyVapour: every aircraft over the day's trail height (PlaneOut::Vapour above 0), a near
		// shape or a far copy alike, to the air's kit, which draws it in the world out to its own 15 km (so the overview,
		// where nine in ten have no mesh of their own, sees them too). Its live engines placed as the flight core places a
		// point on it (AirShow::Show::Local: X forward, Y right, Z up, by heading, climb and bank), at most four, a dead one
		// left out (no strip). Not shown, falling or on the ground: none this frame, and the kit told once (below the loop).
		// (with a hold of AirParts::VapourHoldM under the height for one that trailed: one flying at the height itself
		// does not blink its trails on and off; air/planelooks)
		const bool bVapourHeld = bVapourDraw && P.Vapour <= 0.0 && S.Show.TrailM > 0.0 && P.At.Z > S.Show.TrailM - AirParts::VapourHoldM
			&& std::binary_search(S.VapourWas.begin(), S.VapourWas.end(), P.Key);
		if (bVapourDraw && P.bShown && !P.bFalling && !P.bOnGround && (P.Vapour > 0.0 || bVapourHeld))
		{
			const std::pair<std::string, bool> VapourWhich(P.Model, P.bFighter);
			auto VapourShape = S.VapourEngines.find(VapourWhich);
			if (VapourShape == S.VapourEngines.end())
			{
				VapourShape = S.VapourEngines.emplace(VapourWhich, AirShow::ShapeOf(P.Model, P.bFighter).Engines).first;
			}
			const double TrailHdg = FMath::DegreesToRadians(P.Heading), TrailGam = FMath::DegreesToRadians(P.Pitch), TrailBnk = FMath::DegreesToRadians(P.Bank);
			const AirShow::Vec TrailAhead(FMath::Sin(TrailHdg) * FMath::Cos(TrailGam), FMath::Cos(TrailHdg) * FMath::Cos(TrailGam), FMath::Sin(TrailGam));
			const AirShow::Vec TrailRight0(FMath::Cos(TrailHdg), -FMath::Sin(TrailHdg), 0.0);
			const AirShow::Vec TrailUp0 = TrailRight0.Cross(TrailAhead);
			const AirShow::Vec TrailRight = TrailRight0 * FMath::Cos(TrailBnk) - TrailUp0 * FMath::Sin(TrailBnk);
			const AirShow::Vec TrailUp = TrailUp0 * FMath::Cos(TrailBnk) + TrailRight0 * FMath::Sin(TrailBnk);
			VapourLive.Reset();
			for (size_t EngineN = 0; EngineN < VapourShape->second.size() && VapourLive.Num() < 4; ++EngineN)
			{
				if (std::find(P.DeadEngines.begin(), P.DeadEngines.end(), static_cast<int>(EngineN) + 1) == P.DeadEngines.end())
				{
					const AirShow::Vec& Engine0 = VapourShape->second[EngineN];
					const AirShow::Vec TrailAt = P.At + TrailAhead * Engine0.X + TrailRight * Engine0.Y + TrailUp * Engine0.Z;
					VapourLive.Add(World(TrailAt.X, TrailAt.Y, TrailAt.Z));
				}
			}
			const AirShow::Vec TrailVel = TrailAhead * P.Speed;
			AirParts::VapourMove(Effects.Get(), S.Show.AirNow(), P.Key, World(P.At.X, P.At.Y, P.At.Z), WorldVector(TrailVel.X, TrailVel.Y, TrailVel.Z),
				static_cast<float>(FMath::Max(P.Vapour, bVapourHeld ? AirParts::VapourHeldStrength : 0.0)), VapourLive, VapourCover, static_cast<float>(P.Span));
			S.VapourKeys.push_back(P.Key);
		}
		TObjectPtr<UProceduralMeshComponent>* Have = Planes.Find(P.Key);
		if (!P.bShown || (bNoField && P.bOnGround))
		{
			if (Have && *Have)
			{
				(*Have)->SetVisibility(false);
			}
			if (FPlaneMade* Hidden = PlaneMade.Find(P.Key))
			{
				ShowDiscs(*Hidden, false);
				// (out of the picture: no copy, and no move from where it was when it comes back)
				Hidden->bCopy = false;
				Hidden->bWas = false;
			}
			continue;
		}
		const auto Flown = S.Show.Groups().find(P.Group);
		const bool bTorpedo = !P.bFighter && Flown != S.Show.Groups().end() && Flown->second.Strike == "torpedo";
		UProceduralMeshComponent* Mesh = PlaneMesh(P.Key, AirParts::Wide(P.Model), AirParts::Wide(P.Nation), P.bFighter, P.Span, bTorpedo, HullTriangle(P));
		if (!Mesh)
		{
			continue;
		}
		const AirRough::Pose Rides = RoughLaid(P); // (the row "flyRoughAir"; off, as the show has her)
		const FQuat Attitude = FRotator(Rides.Pitch, Rides.Heading, Rides.Bank).Quaternion() * HalfRound;
		const FVector Where = World(Rides.At.X, Rides.At.Y, Rides.At.Z);
		const double Away = FVector::Dist(Where, EyeAt) / U;
		const FTransform Now(Attitude, Where);
		FPlaneMade* Lit = PlaneMade.Find(P.Key);
		if (Lit)
		{
			const double Reach = (P.bOnGround ? AirParts::ShadowGroundM : AirParts::ShadowFarM) * AirParts::ShadowScale() * (Lit->bShadow ? 1.1 : 1.0);
			const bool bShadow = Away < Reach;
			if (bShadow != Lit->bShadow)
			{
				Mesh->SetCastShadow(bShadow);
				Lit->bShadow = bShadow;
			}
		}
		// The near shape within 300 m of the eye (and for the ridden aircraft), the far one past 450 m; through a long lens a
		// bomber whose meshes are shared by as far as she looks (NearAway).
		// (the timing eye's "box" rider, -TheaterAirTimeEye, ridden as the close view rides: TimeEyeKey is -1 otherwise)
		// (release 2, row flyBombEye: the bomber the bomb run's eye goes with, ridden as the close view's)
		const bool bRidden = (S.bClose && S.Subject.Plane == P.Key) || (bBombEyeOn && S.BombEye.Now().Plane == P.Key)
			|| (bBombEyeOn && S.LookBack.On() && S.LookBack.Now().Plane == P.Key) // (row flyCityBurns: the one looked back past)
			|| (bBombEyeOn && S.ShipFilm.On() && S.ShipFilm.Now().Plane == P.Key) // (row flyShipFilm: the one gone in behind)
			|| (bBombEyeOn && S.BailFilm.On() && S.BailFilm.Now().Plane == P.Key) // (row flyBailFilm: the one her crew leaves)
			|| (bBombEyeOn && S.ClashFilm.On() && S.ClashFilm.Now().Plane == P.Key) // (row flyClashFilm: the one gone in behind, or beside)
			|| (bBombEyeOn && S.CrashFilm.On() && S.CrashFilm.Now().Plane == P.Key) // (row flyCrashFilm: the one about to be struck)
			|| (bBombEyeOn && S.Roam.On() && S.Roam.Now().Plane == P.Key) // (row flyRoam: the one it is with)
			|| (bBombEyeOn && S.LastShot.On() && S.LastShot.Now().Plane == P.Key) // (row flyLastShot: the one it begins beside)
			|| (TimeEyeKey >= 0 && P.Key == TimeEyeKey);
		// (held on the near shape while its bay doors are open: the far shape has no bay, the art director, 06:48Z)
		// (a finer B-17 past the most close-up copies a battle keeps stays on her far shape, as a copy with the rest, and a new
		// one while so many are nearer; the ridden one never: B17FineNearRoom, the rule "b17Fine")
		const bool bNearAsked = Lit && Lit->bTwoShapes && (bRidden || (AirNearest::Wanted(Lit->bNear || FarStruck(*Lit, P.Key), Lit->bBay && P.Bay > 0.0, NearAway(*Lit, Away)) && B17FineNearRoom(*Lit, P.Key)));
		// (the row "flyTornOff": one that has lost a wing or her tail stays on her own torn shape, or it would grow back far off)
		const bool bNearShape = bNearAsked || (Lit && Lit->bTwoShapes && HullTorn(*Lit, P));
		if (Lit && Lit->bFine && !bNearShape)
		{
			HullAhead(*Lit, P, Away);
		}
		if (Lit && Lit->bTwoShapes && !bNearShape)
		{
			SkinAhead(*Lit, P, Away); // (a painted aircraft's own number; nothing for any other)
		}
		// (the row "flyPropSpin", or "flyPropBlur": one with an engine stopped and feathered stays on its own mesh, where its
		// still blades are)
		const bool bFeatheredFar = (S.PropSpinOn == 1 || S.PropBlurOn == 1) && P.bFeathered && !P.DeadEngines.empty() && ScrewHazeInk();
		// (the row "flyHitSkin": one struck, among the nearest MostMarkHeld within MarkNearM, stays on her own mesh, where her
		// strikes are laid: DrawMarks, the frame before)
		const bool bStruckHeld = S.HitSkinOn == 1 && MarkHeld.Contains(P.Key);
		// (the row "flyRealWreck": one that has lost a wing or her tail and still falls is drawn as what is left of her)
		const bool bTornHeld = Lit && WreckHolds(*Lit, P, Away);
		// (the row "flyFarPaint": in her painted sheets to the horizon, AirBattleFar.inl; false for any that is not, or not yet)
		if (!bTornHeld && bCopiesOn && Lit && Lit->bTwoShapes && !bNearShape && !bStruckHeld && FarDraw(*Lit, Mesh, P, Now, Away / Enlarged, bFeatheredFar))
		{
			++CopiesDrawn;
			continue;
		}
		if (!bTornHeld && bCopiesOn && Lit && Lit->bTwoShapes && !bNearShape && !bFeatheredFar && !bStruckHeld)
		{
			// (with the row "flyFarPaint" a narrower lens carries the light shape farther out, as it does the bombs'; without it
			// it brings it nearer, as it always has. One whose paint is still being laid has none)
			const double FarSeen = S.FarPaintOn == 1 ? Away / Enlarged : Away * Enlarged;
			const bool bLightWanted = FarSeen > LightFromM * (Lit->bCopy && Lit->bLight ? 0.9 : 1.0) && !(Lit->Far.IsValid() && !Lit->Far->bFailed);
			UStaticMesh* Still = bLightWanted ? PlaneStill(Lit->Shape, true) : nullptr;
			const bool bLight = Still != nullptr;
			if (!Still)
			{
				Still = PlaneStill(Lit->Shape, false);
			}
			const FString CopiesKey = Lit->Shape + (bLight ? TEXT("|light") : TEXT("|far")) + (Lit->bShadow ? TEXT("|shadow") : TEXT("|plain"));
			if (FPlaneCopies* Group = Still ? CopiesFor(CopiesKey, Lit->bShadow, Still, bLight ? PlaneInk.Get() : InkFor(Lit->Shape, true)) : nullptr)
			{
				if (!Lit->bCopy)
				{
					OffOwnMesh(P.Key, Mesh, *Lit);
					Lit->bCopy = true;
				}
				Lit->bLight = bLight;
				Group->Keys.Add(P.Key);
				Group->At.Add(Now);
				Group->Before.Add(Lit->bWas ? Lit->Was : Now);
				Lit->Was = Now;
				Lit->bWas = true;
				++CopiesDrawn;
				continue;
			}
		}
		// On its own mesh: moved before it is shown, so that one coming back from a copy is not drawn a frame where it
		// was when it became one.
		Mesh->SetWorldLocationAndRotation(Where, Attitude);
		if (Lit)
		{
			FarBladesOff(*Lit, Mesh); // (the row "flyFarPaint": the whole of her on it again)
		}
		if (bTornHeld && WreckRest(*Lit, Mesh, P, Away))
		{
			Lit->bCopy = false;
			Lit->bLight = false;
			Lit->Was = Now;
			Lit->bWas = true;
			continue;
		}
		Mesh->SetVisibility(true);
		if (Lit)
		{
			Lit->bCopy = false;
			Lit->bLight = false;
			Lit->Was = Now;
			Lit->bWas = true;
			if (Lit->bTwoShapes)
			{
				PlaneNear(P.Key, Mesh, bNearShape);
				if (S.PropSpinOn == 1 || S.PropBlurOn == 1)
				{
					FarScrews(*Lit, Mesh, P, !bNearShape);
				}
			}
		}
		// (the row "flyB17New": her own meshes, her doors among them, and the paint over her once it is laid)
		if (Lit && Lit->bHull && Lit->bNear)
		{
			HullFly(*Lit, Mesh, P, Away);
			SkinFly(*Lit, Mesh, P, Away); // (any other painted aircraft: hers do nothing for each other's)
		}
		// Its bay doors as the flight core has them, while it is near (turned only when they have moved), and its racked
		// load gone once its stick begins to fall.
		if (FPlaneMade* Bay = PlaneMade.Find(P.Key); Bay && Bay->bBay)
		{
			if (Bay->bNear && FMath::Abs(P.Bay - Bay->BayShown) > 0.004)
			{
				if (const AirParts::FShape* Near = AirParts::Shapes().Find(Bay->Shape); Near && Near->Doors.Num() == 2)
				{
					for (int32 K = 0; K < 2; ++K)
					{
						TArray<FVector> Points, Normals;
						AirParts::TurnDoor(Near->Doors[K], FMath::Clamp(P.Bay, 0.0, 1.0) * FMath::Min(80.0, Near->Doors[K].Most), Points, Normals);
						Mesh->UpdateMeshSection(2 + K, Points, Normals, TArray<FVector2D>(), Near->Doors[K].Colors, TArray<FProcMeshTangent>());
					}
					Bay->BayShown = P.Bay;
				}
			}
			if (P.bBombsGone != Bay->bBombsGone)
			{
				Bay->bBombsGone = P.bBombsGone;
				if (Mesh->GetNumSections() > 4 && Bay->Hung.IsEmpty())
				{
					Mesh->SetMeshSectionVisible(4, Bay->bNear && !Bay->bBombsGone);
				}
			}
		}
		// (the row "flyGunsTurn": her turrets and hand guns turned to their fire while she is near)
		if (FPlaneMade* Gunned = PlaneMade.Find(P.Key); Gunned && Gunned->bGuns && Gunned->bNear)
		{
			TurnGuns(*Gunned, Mesh, P, Attitude);
		}
		// (the row "flyBombLook": the real bombs still hanging in her, seen while her doors are open, or always where she
		// carries them outside: each gone from its place as it falls, all of them with her last)
		if (FPlaneMade* Loaded = PlaneMade.Find(P.Key); Loaded && Loaded->bNear && !Loaded->Hung.IsEmpty() && Mesh->GetNumSections() > 4)
		{
			if (const AirParts::FHung* HungNow = AirParts::Hungs().Find(Loaded->Hung))
			{
				const bool bHangs = P.StickAway < static_cast<int32>(HungNow->Load.At.size()) && (!Loaded->bBay || P.Bay > 0.0);
				if (bHangs && P.StickAway != Loaded->HungAway)
				{
					Loaded->HungAway = P.StickAway;
					Mesh->UpdateMeshSection(4, AirParts::HungLeft(*HungNow, P.StickAway), HungNow->Normals, TArray<FVector2D>(), HungNow->Colors, TArray<FProcMeshTangent>());
				}
				if (bHangs != Loaded->bHungShown)
				{
					Loaded->bHungShown = bHangs;
					Mesh->SetMeshSectionVisible(4, bHangs);
				}
			}
		}
		// Its airscrews turning while it is near: a falling aircraft's windmill slower. A dead engine's airscrew (the
		// audit of 22 November: they all turned on) windmills slower, or once feathered stands still, its blades edge on
		// to the wind.
		if (FPlaneMade* Turning = PlaneMade.Find(P.Key); Turning && Turning->bNear && Turning->Discs.Num() > 0)
		{
			ShowDiscs(*Turning, true); // (shown again with an aircraft that was out of sight while near)
			if (Turning->DiscEngine.Num() != Turning->Discs.Num())
			{
				TakeDiscEngines(*Turning, AirShow::ShapeOf(P.Model, P.bFighter));
			}
			const double Turns = P.bFalling ? ScrewTurns * 0.3 : ScrewTurns;
			const double Angle = FMath::Fmod(RealT * Turns * 360.0 + Turning->Phase, 360.0);
			for (int32 K = 0; K < Turning->Discs.Num(); ++K)
			{
				UProceduralMeshComponent* Disc = Turning->Discs[K].Get();
				if (!Disc)
				{
					continue;
				}
				const auto DeadIt = std::find(P.DeadEngines.begin(), P.DeadEngines.end(), Turning->DiscEngine[K]);
				const bool bDead = DeadIt != P.DeadEngines.end();
				// (flyEngineOut, PlaneOut::DeadTurned: a feathered airscrew running down. Under 0 it still turns too fast for
				// its blades to be seen: its disc as a live one's. From 0 its blades are shown, turned that many degrees since
				// they showed and slowing to their stop. None told, the row off: stopped at once where it stands, as before.)
				const size_t DeadNth = bDead ? static_cast<size_t>(DeadIt - P.DeadEngines.begin()) : 0;
				const double RunDown = bDead && DeadNth < P.DeadTurned.size() ? P.DeadTurned[DeadNth] : 0.0;
				const bool bStill = bDead && P.bFeathered && RunDown >= 0.0;
				if (Turning->DiscStill[K] != bStill && Disc->GetNumSections() > 1)
				{
					Turning->DiscStill[K] = bStill;
					Disc->SetMeshSectionVisible(0, !bStill);
					Disc->SetMeshSectionVisible(1, bStill);
				}
				const double Own = bStill ? (RunDown > 0.0 ? FMath::Fmod(Turning->Phase + RunDown, 360.0) : Turning->Phase)
					: bDead && !P.bFeathered ? FMath::Fmod(RealT * Turns * 0.45 * 360.0 + Turning->Phase, 360.0) : Angle;
				Disc->SetRelativeRotation(FRotator(0.0, 0.0, Own + K * 23.0));
			}
		}
	}
	// (the row flyVapour) Each aircraft that trailed the frame before and does not now (under the trail height, falling,
	// hidden, landed, or gone from the show) told once: no new strips; what is in the air lives out its life. Held from one
	// frame to the next only, so a clock sought back reads the frame it lands on, and the kit clears its own pieces.
	if (bVapourDraw)
	{
		std::sort(S.VapourKeys.begin(), S.VapourKeys.end());
		for (const int VapourGone : S.VapourWas)
		{
			if (!std::binary_search(S.VapourKeys.begin(), S.VapourKeys.end(), VapourGone))
			{
				AirParts::VapourStop(Effects.Get(), VapourGone);
			}
		}
	}
	for (TPair<int32, TObjectPtr<UProceduralMeshComponent>>& Pair : Planes)
	{
		if (!Seen.Contains(Pair.Key) && Pair.Value)
		{
			Pair.Value->SetVisibility(false);
			if (FPlaneMade* Gone = PlaneMade.Find(Pair.Key))
			{
				ShowDiscs(*Gone, false);
				Gone->bCopy = false;
				Gone->bWas = false;
			}
		}
	}
	// Every ten seconds a line of how many copies (for the Mac's readings).
	if (bCopiesOn && RealT >= CopiesLogAt)
	{
		CopiesLogAt = RealT + 10.0;
		int32 Own = 0;
		for (const TPair<int32, TObjectPtr<UProceduralMeshComponent>>& Pair : Planes)
		{
			Own += Pair.Value && Pair.Value->IsVisible() ? 1 : 0;
		}
		UE_LOG(LogTheater, Display, TEXT("Air battle: %d aircraft drawn as copies, %d on their own meshes, and %d bombs falling as copies, in %d meshes the frame before (lens %.0f degrees)."),
			CopiesDrawn, Own, BombsDrawnWas, CopiesMeshes, Lens);
	}
	// The strikes on those near the eye, laid on their skins; taken up from the rest.
	DrawMarks(EyeAt);
	DrawTally(EyeAt);
	DrawTroops(EyeAt); // (release 2: the column under a raid on troops, sent with the copies below: AirBattleTroops.cpp)
	DrawNoseArt(EyeAt);
	// The small things, laid afresh each frame in one mesh: a parachute's canopy and its airman, a torn piece of a
	// wreck tumbling; a bomb or a torpedo falling a copy of its own mesh (AS2), sent with the aircraft's copies.
	FMiniatureMesh Things;
	const double AirNowDrawn = S.Show.AirNow();
	const double AirStep = BombsAirWas >= 0.0 ? AirNowDrawn - BombsAirWas : 0.0;
	BombsAirWas = AirNowDrawn;
	BombsDrawn = 0;
	// (a real crew gets out, up to ten from a B-17, so three lost together hang thirty canopies: every one is drawn, the
	// audit of 22 November; past 600 m from the eye with fewer sides and no rigging, past 2.5 km as a plain canopy and
	// its man, and only past the nearest MostChutes, the farthest first, are any left out)
	constexpr int32 MostChutes = 240;
	double ChuteFar = TNumericLimits<double>::Max();
	{
		TArray<double> Aways;
		for (const AirShow::Thing& T : S.Show.Things())
		{
			if (T.Kind == AirShow::ThingKind::Chute)
			{
				Aways.Add(FVector::Dist(World(T.At.X, T.At.Y, T.At.Z), EyeAt) / U);
			}
		}
		if (Aways.Num() > MostChutes)
		{
			Aways.Sort();
			ChuteFar = FMath::Max(600.0, Aways[MostChutes - 1]);
		}
	}
	// (one man at a time, laid here and copied into the mesh; the sun as the show's axes have it)
	static AirBail::Mesh BailMesh;
	TArray<int32> BailAt;
	const FVector SunHere = GetActorTransform().InverseTransformVectorNoScale(TowardSun()).GetSafeNormal();
	const AirShow::Vec BailSun(SunHere.Y, SunHere.X, SunHere.Z);
	for (const AirShow::Thing& T : S.Show.Things())
	{
		const FVector At = World(T.At.X, T.At.Y, T.At.Z);
		switch (T.Kind)
		{
		case AirShow::ThingKind::Chute:
		{
			const double Away = FVector::Dist(At, EyeAt) / U;
			if (Away > ChuteFar)
			{
				break;
			}
			// (a man of his own, SetBail: his way out, his fall, the silk as it fills and what he does under it; the
			// kit's metres to the world's as World does it, X east and Y north to Y and X)
			if (T.Man.bOn)
			{
				BailMesh.Clear();
				AirBail::Draw(BailMesh, T.Man, T.At, T.Vel, T.Age, Away / Enlarged, BailSun, S.Show.BailsIn());
				for (int32 K = 0; K < static_cast<int32>(BailMesh.Points.size()); ++K)
				{
					const AirShow::Vec& P = BailMesh.Points[K];
					const AirShow::Vec& N = BailMesh.Facings[K];
					const AirShow::Vec& Ink = BailMesh.Colours[K];
					BailAt.Add(Things.Add(At + FVector(P.Y, P.X, P.Z) * U, FVector(N.Y, N.X, N.Z), FLinearColor(Ink.X, Ink.Y, Ink.Z).ToFColor(true)));
				}
				for (int32 K = 0; K < static_cast<int32>(BailMesh.Outward.size()); ++K)
				{
					const AirShow::Vec& Out = BailMesh.Outward[K];
					Things.Face(BailAt[BailMesh.Triangles[K * 3]], BailAt[BailMesh.Triangles[K * 3 + 1]], BailAt[BailMesh.Triangles[K * 3 + 2]], FVector(Out.Y, Out.X, Out.Z));
				}
				BailAt.Reset();
				break;
			}
			const int32 Sides = Away < 600.0 ? 14 : Away < 2500.0 ? 8 : 5;
			if (T.bOpen)
			{
				Things.Pillar(At + FVector(0.0, 0.0, 5.2 * U), 3.6 * U, 0.9 * U, 1.7 * U, AirParts::Silk, Sides);
				if (Away < 600.0)
				{
					for (const double Side : { -1.0, 1.0 })
					{
						Things.Rod(At + FVector(0.0, 0.0, 1.6 * U), At + FVector(Side * 3.2 * U, 0.0, 5.2 * U), 0.03 * U, AirParts::Silk, 3);
					}
				}
			}
			else
			{
				Things.Limb(At + FVector(0.0, 0.0, 1.6 * U), At + FVector(0.0, 0.0, 4.0 * U), 0.15 * U, 0.35 * U, AirParts::Silk, FMath::Min(6, Sides));
			}
			Things.Limb(At, At + FVector(0.0, 0.0, 1.7 * U), 0.22 * U, 0.2 * U, AirParts::Airman, FMath::Min(6, Sides));
			break;
		}
		case AirShow::ThingKind::Piece:
		{
			if (HullPiece(T, At))
			{
				break; // (the row "flyTornOff": it is the new B-17's own wing, tail or fuselage)
			}
			if (WreckPiece(T, At, FVector::Dist(At, EyeAt) / (U * Enlarged)))
			{
				break; // (the row "flyRealWreck": any other aircraft's, and every torn scrap)
			}
			const double Turn = FMath::RadiansToDegrees(T.Spin * T.Age) + T.Key * 37.0;
			const double Side = FMath::Max(0.3, T.Size);
			Things.Box(At, FVector(Side * U, Side * 0.6 * U, 0.08 * U), (T.Key % 3 == 0) ? AirParts::Scorched : AirParts::Skin, Turn, Turn * 0.7);
			break;
		}
		case AirShow::ThingKind::Bomb:
		{
			const FVector Velocity = WorldVector(T.Vel.X, T.Vel.Y, T.Vel.Z);
			const FVector Way = Velocity.GetSafeNormal();
			// (the row "flyBombLook": the real bomb or torpedo her aircraft carried, a copy of its own mesh, the fine one
			// near the eye; off, or with none named or none made, the rod's copies as before)
			FPlaneCopies* RealBomb = S.BombLookOn == 1 && bCopiesOn && T.Sort >= 0
				? BombCopiesOf(T.Sort, FVector::Dist(At, EyeAt) > BombNearM * U * Enlarged) : nullptr;
			if (FPlaneCopies* Falling = RealBomb ? RealBomb : bCopiesOn ? BombCopies(T.bTorpedo) : nullptr)
			{
				// (AS2: a copy of the bomb's mesh, along its fall; where it was a frame before from its velocity and the
				// air time the frame drew on, none on the first frame or a clock run back)
				FQuat Stands = FRotationMatrix::MakeFromX(Way.IsNearlyZero() ? FVector(0.0, 0.0, -1.0) : Way).ToQuat();
				if (RealBomb)
				{
					// (as the air takes its fins it rocks a few degrees about its fall and steadies; one stowed nose up
					// leaves tail first and swings over: AirBombs::Sway, about the bomb's own axes)
					double NoseUp = 0.0, NoseAside = 0.0;
					AirBombs::Sway(T.Age, T.Sway, T.bTailFirst, T.bTorpedo, NoseUp, NoseAside);
					Stands = Stands * FRotator(FMath::RadiansToDegrees(NoseUp), FMath::RadiansToDegrees(NoseAside), 0.0).Quaternion();
				}
				const FTransform Here(Stands, At);
				FTransform There = Here;
				if (AirStep > 0.0 && AirStep < 1.0)
				{
					There.SetLocation(At - Velocity * AirStep);
				}
				Falling->Keys.Add(T.Key);
				Falling->At.Add(Here);
				Falling->Before.Add(There);
				++BombsDrawn;
				break;
			}
			const double Long = (T.bTorpedo ? 5.5 : 2.0) * U;
			Things.Rod(At - Way * Long * 0.5, At + Way * Long * 0.5, (T.bTorpedo ? 0.28 : 0.2) * U, AirParts::Casing, 6);
			break;
		}
		}
	}
	// The copies' places sent, once for all of them: the aircraft's and the bombs'.
	SendCopies();
	BombsDrawnWas = BombsDrawn;
	Small->ClearAllMeshSections();
	if (Things.Vertices.Num() > 0)
	{
		Small->CreateMeshSection(0, Things.Vertices, Things.Triangles, Things.Normals, TArray<FVector2D>(), Things.Colors, TArray<FProcMeshTangent>(), false);
		Small->SetMaterial(0, PlainInk);
	}
	// The blasts' torn flames: streaming on with what is left of the aircraft for a moment, then out.
	for (int32 K = Torn.Num() - 1; K >= 0; --K)
	{
		FTorn& Flame = Torn[K];
		Flame.At += Flame.Velocity * Real;
		Flame.Velocity *= FMath::Max(0.0, 1.0 - Real * 0.8);
		if (Flame.Kit)
		{
			Flame.Kit->TrailMove(S.Show.AirNow(), Flame.Key, Flame.At, Flame.Velocity);
		}
		if (RealT >= Flame.Until)
		{
			if (Flame.Kit)
			{
				Flame.Kit->TrailStop(Flame.Key);
			}
			Torn.RemoveAt(K);
		}
	}
}

void AAirBattle::PlayEffects()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_PlayEffects);
	THEATER_SPEED_SCOPE(AirEffects);
	FAirBattleState& S = *State;
	const double Now = S.Show.AirNow();
	const double U = UnitsPerMetre;
	const FVector Listener = Eye ? Eye->GetActorLocation() : FVector::ZeroVector;
	// (rule 13 holds the eye off a fuel ball for its first 2 s on the air clock, the life the kit gives it; a replay's
	// clock run back drops them too)
	BallsNear.RemoveAll([Now](const FFuelBallNear& Ball) { return Now - Ball.Born > 2.0 || Now < Ball.Born - 1.0; });
	// A fighter's fixed guns of one kind fire together, and are heard as one take: one recording laid once a barrel on
	// the same frame adds up in step (four barrels +12 dB, eight +18, and locked together, into the limiter), where real
	// guns firing out of step add up as their power, 10 log10 N. So each aircraft's fixed guns of a kind share one key
	// (below every real gun's key), and its take plays at the square root of how many of them fire this frame.
	auto WingKey = [](int32 Key, const std::string& What)
	{
		return -1 - ((Key / 64) * 4 + (What == "cannon20" ? 0 : What == "hmg" ? 1 : 2));
	};
	TMap<int32, int32> WingBarrels;
	for (const AirShow::Fx& E : S.Show.Effects)
	{
		if (E.Kind == AirShow::FxKind::Gun && E.Text == "fixed" && !ShipGuns::IsStream(E.Key))
		{
			++WingBarrels.FindOrAdd(WingKey(E.Key, E.What));
		}
	}
	// A gunner's twin mount (a turret's two guns side by side in one opening, laid and fired together) is one take too,
	// by the same rule: two takes laid on the same frame added in step, +6 dB and locked (the Bremen r2d film, 22 Nov:
	// a B-17 box's gunners at the ridden Fw 190 held the limiter down for 10 s, twin lays 1-3 dB over what one take can
	// reach). The mount is found by where its guns are, not by how the show numbers them: guns of one aircraft, of one
	// kind and mount, within a metre of each other this frame. It is heard under its lowest gun's key, moved out of the
	// guns' own range (MountKey), or under the key it is already heard under, at the square root of how many of the guns
	// heard under that key fire this frame.
	auto MountKey = [](int32 Key) { return -(1 << 30) - Key; };
	TMap<int32, int32> MountOf;
	TMap<int32, int32> MountGuns;
	{
		TArray<const AirShow::Fx*> Loose;
		for (const AirShow::Fx& E : S.Show.Effects)
		{
			if (E.Kind == AirShow::FxKind::Gun && E.Text != "fixed" && !ShipGuns::IsStream(E.Key))
			{
				Loose.Add(&E);
			}
		}
		TArray<int32> Lowest;
		Lowest.SetNum(Loose.Num());
		for (int32 I = 0; I < Loose.Num(); ++I)
		{
			Lowest[I] = I;
			const AirShow::Fx& A = *Loose[I];
			for (int32 J = 0; J < I; ++J)
			{
				const AirShow::Fx& B = *Loose[J];
				const double Dx = A.At.X - B.At.X, Dy = A.At.Y - B.At.Y, Dz = A.At.Z - B.At.Z;
				if (A.Key / 64 == B.Key / 64 && A.What == B.What && A.Text == B.Text && Dx * Dx + Dy * Dy + Dz * Dz < 1.0)
				{
					Lowest[I] = Lowest[J];
					break;
				}
			}
		}
		TMap<int32, int32> LowestKey;
		for (int32 I = 0; I < Loose.Num(); ++I)
		{
			if (int32* Low = LowestKey.Find(Lowest[I]))
			{
				*Low = FMath::Min(*Low, Loose[I]->Key);
			}
			else
			{
				LowestKey.Add(Lowest[I], Loose[I]->Key);
			}
		}
		// (a mount one of whose guns is already heard keeps that gun's key, so guns that come in on different frames,
		// as when the show's nearest-guns cut drops one for a frame, still make one take)
		TMap<int32, int32> HeardUnder;
		for (int32 I = 0; I < Loose.Num(); ++I)
		{
			if (const int32* Was = WingOf.Find(Loose[I]->Key))
			{
				if (!HeardUnder.Contains(Lowest[I]))
				{
					HeardUnder.Add(Lowest[I], *Was);
				}
			}
		}
		for (int32 I = 0; I < Loose.Num(); ++I)
		{
			const int32 Shared = HeardUnder.Contains(Lowest[I]) ? HeardUnder.FindRef(Lowest[I]) : MountKey(LowestKey.FindRef(Lowest[I]));
			MountOf.Add(Loose[I]->Key, Shared);
			++MountGuns.FindOrAdd(Shared);
		}
	}
	for (const AirShow::Fx& E : S.Show.Effects)
	{
		const AirShow::Vec OnHer = RoughAt(E); // (the row "flyRoughAir": what is an aircraft's, on her as she is drawn; off, E.At)
		const FVector At = World(OnHer.X, OnHer.Y, OnHer.Z);
		switch (E.Kind)
		{
		case AirShow::FxKind::Gun:
		{
			// The first attack run on a ship (the guns-fire-back picture): her light guns laid on an attacker within
			// GunsReach of her, a battleship or a carrier where the battle has one (Pearl Harbor's first was a destroyer
			// in a nest, and the picture is for Battleship Row). He is the aircraft nearest where they are laid (their
			// lead puts him a little short of it).
			if (GunsRealT < 0.0 && ShipGuns::IsStream(E.Key) && !S.bFlying
				&& (CapitalShips.Num() == 0 || CapitalShips.Contains((E.Key - ShipGuns::StreamBase) / 64)))
			{
				const AirShow::PlaneOut* On = nullptr;
				double Nearest = 400.0;
				for (const AirShow::PlaneOut& P : S.Show.Planes())
				{
					const double Off = (P.At - E.Aim).Length();
					if (P.bShown && !P.bOnGround && !P.bFalling && Off < Nearest)
					{
						Nearest = Off;
						On = &P;
					}
				}
				const double Range = On ? (On->At - E.At).Length() : GunsReach + 1.0;
				if (On && Range <= GunsReach)
				{
					GunsRealT = RealT;
					GunsShip = (E.Key - ShipGuns::StreamBase) / 64;
					GunsOn = On->Key;
					GunsPlane = World(On->At.X, On->At.Y, On->At.Z);
					const FString* Name = ShipNames.Find(GunsShip);
					UE_LOG(LogTheater, Display, TEXT("Air battle: guns fire back picture on %s, her light guns on a %s %.0f m off, %.0f m up"),
						Name ? **Name : TEXT("a ship"), *AirParts::Wide(On->Model), Range, On->At.Z);
				}
			}
			// (in the kit for the muzzle's height, kept while the gun fires unless it passes the clouds' base)
			FBattleEffects* const* Was = GunKits.Find(E.Key);
			FBattleEffects* const Before = Was ? *Was : nullptr;
			FBattleEffects* const Kit = KitAt(At, Before);
			if (Before && Before != Kit)
			{
				Before->AirGunStop(E.Key);
			}
			if (Kit)
			{
				GunKits.Add(E.Key, Kit);
				const FString* Nation = GunNations.Find(E.Key / 64); // (the gun's key names its aircraft: Key * 64 + gun)
				// ("Falling cases", flyGunCases: a bomber's hand-held gun, at a waist window, kept its spent cases inside;
				// the kit throws none for "<kind>/kept", battle-fx-air-cases.json)
				const FString GunKind = S.bGunCases && E.Text == "hand" ? AirParts::Wide(E.What) + TEXT("/kept") : AirParts::Wide(E.What);
				// (the row "flyGunsTurn": from the muzzle as it is drawn turned, to the same place; none kept with it off)
				const FVector* const Swung = GunSwung.Find(E.Key);
				// (the row "flyShipGuns": a ship's stream out of a real gun on her model, as she lies this frame)
				FVector Muzzle = Swung ? At + *Swung : At, GunAim = World(E.Aim.X, E.Aim.Y, E.Aim.Z);
				bool bGunHolds = false; // (the row "flyShipGunsTurn": its barrels are not on the plane yet)
				if (S.ShipGunsOn == 1 && Stage && ShipGuns::IsStream(E.Key))
				{
					Stage->LightGunAt((E.Key - ShipGuns::StreamBase) / 64, E.Key & 63, Now, GunAim, Muzzle, bGunHolds);
				}
				if (bGunHolds)
				{
					Kit->AirGunStop(E.Key);
					break;
				}
				AirParts::AirGun(Kit, Now, E.Key, Muzzle, GunAim, WorldVector(E.Vel.X, E.Vel.Y, E.Vel.Z), GunKind, static_cast<float>(E.Rate),
				                 static_cast<float>(E.Mv * U), Nation ? *Nation : FString());
			}
			// The burst heard (mix.json air.gunsByCalibre): takes laid end to end while the trigger is down, each the
			// mix's part of its recording (the firing, without the range's echo), the next one due as that part ends.
			// Every gun seen firing is heard (Brian, 21 November 16:21Z: "when ever there is gun fire make sure the sound
			// of the guns happens. that didnt happen with the german plane"): the ridden aircraft's own guns at the eye,
			// unplaced (air.closeView.ownGuns), the rest at the muzzle and carried along with it while they play.
			const bool bOwnGuns = S.bClose && E.Key / 64 == S.Subject.Plane;
			// (a ship's light guns of one kind are heard as one battery, under one key: ShipGuns::HeardKey; laid where
			// its mount fires, and left there, as the ship hardly moves while a take plays)
			const bool bShip = ShipGuns::IsStream(E.Key);
			const bool bWing = !bShip && E.Text == "fixed";
			// (a gunner's mount: under the key it was first heard under while it fires, so its take is cut only with
			// the last of its guns, as a wing's)
			const bool bMount = !bShip && !bWing;
			const int32* HeardAs = bMount ? WingOf.Find(E.Key) : nullptr;
			const int32 SoundKey = bShip ? ShipGuns::HeardKey(E.Key, ShipGuns::KindSlot(E.What)) : bWing ? WingKey(E.Key, E.What)
				: HeardAs ? *HeardAs : MountOf.Contains(E.Key) ? MountOf.FindRef(E.Key) : E.Key;
			if ((bWing || bMount) && !WingOf.Contains(E.Key))
			{
				WingOf.Add(E.Key, SoundKey);
				++WingLive.FindOrAdd(SoundKey);
			}
			// (a ship's 20 to 40 mm with takes of their own, row "deepsound", shipLightGuns: begun in LightGunsHeard)
			const bool bOwnTakes = bShip && S.LightGuns.Plays(ShipGuns::KindSlot(E.What));
			if (bOwnTakes)
			{
				S.LightGuns.Fire(E.Key, ShipGuns::KindSlot(E.What), E.Mv, At.X, At.Y, At.Z, FVector::Dist(At, Listener) / U, RealT, 1.0);
			}
			const double* Due = GunHeardAt.Find(SoundKey);
			if (!Due && !bOwnTakes)
			{
				++GunBursts;
			}
			if (!bOwnTakes && (!Due || RealT >= *Due))
			{
				const TSharedPtr<FJsonObject> Calibre = AirParts::MixObject(Mix, TEXT("air.gunsByCalibre"));
				const int32 Turn = S.Arms.Next(E.Key); // (which take of a list; with the row "armsound" the next one each time)
				FString Take;
				float Cut = 0.0f;
				if (E.What == "cannon20" || E.What == "aa25" || E.What == "aa40")
				{
					const TSharedPtr<FJsonObject> Cannon = AirParts::MixObject(Calibre, TEXT("cannon"));
					Take = AirParts::MixTake(Cannon, TEXT("take"), Turn);
					const TArray<TSharedPtr<FJsonValue>>* Part = nullptr;
					if (Cannon.IsValid() && Cannon->TryGetArrayField(TEXT("part"), Part) && Part->Num() == 2)
					{
						Cut = static_cast<float>((*Part)[1]->AsNumber());
					}
				}
				else if (E.What == "hmg")
				{
					const TSharedPtr<FJsonObject> Heavy = AirParts::MixObject(Calibre, TEXT("heavy"));
					Take = AirParts::MixTake(Heavy, E.Text == "fixed" ? TEXT("wing") : E.Text == "turret" ? TEXT("turret") : TEXT("handHeld"), Turn);
					// (partByTake: each heavy take's own stretch of firing, mix v3)
					const TSharedPtr<FJsonObject> Parts = AirParts::MixObject(Heavy, TEXT("partByTake"));
					const TArray<TSharedPtr<FJsonValue>>* Part = nullptr;
					if (Parts.IsValid() && !Take.IsEmpty() && Parts->TryGetArrayField(Take, Part) && Part->Num() == 2)
					{
						Cut = static_cast<float>((*Part)[1]->AsNumber());
					}
				}
				else
				{
					Take = AirParts::MixTake(AirParts::MixObject(Calibre, E.Text == "hand" ? TEXT("handHeldRifle") : TEXT("rifle")), TEXT("takes"), Turn);
				}
				// The next take is due as this one's part ends (a hair early, so the bursts run on without a hole), or
				// at its end where the mix plays it whole; never sooner than the mix's gap after itself.
				double Again = 0.9;
				USoundBase* const Recording = Take.IsEmpty() ? nullptr : SoundOf(*Take);
				if (Recording)
				{
					const double Whole = Recording->GetDuration();
					Again = Cut > 0.0f ? Cut : (Whole > 0.0 && Whole < 10.0 ? Whole : 0.9);
				}
				Again = FMath::Clamp(Again - 0.02, FMath::Max(0.3, AirParts::MixNumber(Mix, TEXT("air.sameTakeGap"), 0.15)), 2.0);
				GunHeardAt.Add(SoundKey, RealT + Again);
				// (a wing's barrels as their power: the square root of how many fire now. The engine's voices: guns near
				// the eye before the far ones, so a near gun is never the one dropped; given before the take begins)
				const float Together = bWing ? FMath::Sqrt(static_cast<float>(FMath::Max(1, WingBarrels.FindRef(SoundKey))))
					: bMount ? FMath::Sqrt(static_cast<float>(FMath::Max(1, MountGuns.FindRef(SoundKey)))) : 1.0f;
				const float Voice = bOwnGuns ? 4.0f : FVector::Dist(At, Listener) < 300.0 * U ? 3.0f : 1.0f;
				UAudioComponent* Played = nullptr;
				if (Recording)
				{
					Played = bOwnGuns ? SoundAtEye(*Take, Together, Cut, false, Voice) : Sound(*Take, At, TEXT("air_guns"), Together, 0.0f, Cut, 0.0f, Voice);
				}
				if (Played)
				{
					++GunTakesLaid;
					// (its takes still playing kept, the finished ones let go)
					TArray<TWeakObjectPtr<UAudioComponent>> Had;
					GunTakes.MultiFind(SoundKey, Had);
					GunTakes.Remove(SoundKey);
					for (const TWeakObjectPtr<UAudioComponent>& Take_ : Had)
					{
						if (Take_.IsValid() && Take_->IsPlaying())
						{
							GunTakes.Add(SoundKey, Take_);
						}
					}
					GunTakes.Add(SoundKey, Played);
					if (!bShip)
					{
						S.Arms.Fires(SoundKey, E.What, E.Text, Together, bOwnGuns);
					}
				}
				else if (Recording)
				{
					++GunTakesFar; // (past its family's silent distance: nothing to hear)
				}
				else
				{
					++GunTakesLost;
				}
			}
			else if (!bOwnGuns && !bShip)
			{
				// (a take laid at the muzzle goes along with the aircraft while it plays: a fighter covers 100 m in one)
				TArray<TWeakObjectPtr<UAudioComponent>> Playing;
				GunTakes.MultiFind(SoundKey, Playing);
				for (const TWeakObjectPtr<UAudioComponent>& Take_ : Playing)
				{
					if (Take_.IsValid() && Take_->IsPlaying() && Take_->GetAttachParent() == nullptr)
					{
						Take_->SetWorldLocation(At);
					}
				}
			}
			// Rounds passing the eye (air.roundsPassing): a gun not the ridden aircraft's whose line of fire passes
			// within the mix's `within` of the eye, more than 30 m out from its muzzle, cracks there now and then.
			if (!bOwnGuns && Eye)
			{
				const FVector Aim = World(E.Aim.X, E.Aim.Y, E.Aim.Z);
				const FVector Line = Aim - At;
				const double Long = Line.Size();
				if (Long > 1.0)
				{
					// (the rounds fly on past the guns' convergence, where the line is aimed, to air.roundsPassing.reach)
					const double Flies = FMath::Max(Long, AirParts::MixNumber(Mix, TEXT("air.roundsPassing.reach"), 1000.0) * U);
					const double Along = FMath::Clamp(FVector::DotProduct(Listener - At, Line / Long), 0.0, Flies);
					const FVector Nearest = At + Line / Long * Along;
					const double Within = AirParts::MixNumber(Mix, TEXT("air.roundsPassing.within"), 40.0) * U;
					// (by the aircraft, not the barrel: its converging guns' lines pass together, and crack as one)
					const int32 Shooter = E.Key / 64;
					const double* Cracked = CrackHeardAt.Find(Shooter);
					if (Along > 30.0 * U && FVector::Dist(Nearest, Listener) < Within && (!Cracked || RealT >= *Cracked))
					{
						CrackHeardAt.Add(Shooter, RealT + FMath::FRandRange(0.12, 0.3));
						const FString Crack = AirParts::MixTake(AirParts::MixObject(Mix, TEXT("air.roundsPassing")), TEXT("takes"), FMath::RandRange(0, 9));
						const FName CrackTake(Crack.IsEmpty() ? TEXT("bullet_crack") : *Crack);
						// (the same take never again inside air.sameTakeGap, whoever fires it: closer, two of them comb)
						const double* Began = TakeStartedAt.Find(CrackTake);
						if (!Began || RealT - *Began >= AirParts::MixNumber(Mix, TEXT("air.sameTakeGap"), 0.15))
						{
							if (Sound(*CrackTake.ToString(), Nearest, TEXT("air_guns"), 1.0f, 0.0f, 0.0f, 0.0f, 3.0f))
							{
								TakeStartedAt.Add(CrackTake, RealT);
								++CracksHeard;
							}
						}
					}
				}
			}
			break;
		}
		case AirShow::FxKind::GunLay:
			// (the row "flyShipGunsTurn") one with its crew on a plane and not firing, or waiting for one: its barrels follow it
			if (Stage)
			{
				Stage->LightGunFollows((E.Key - ShipGuns::StreamBase) / 64, E.Key & 63, Now, World(E.Aim.X, E.Aim.Y, E.Aim.Z), At);
			}
			break;
		case AirShow::FxKind::GunStop:
		{
			FBattleEffects* Kit = nullptr;
			if (GunKits.RemoveAndCopyValue(E.Key, Kit) && Kit)
			{
				Kit->AirGunStop(E.Key);
			}
			GunHeardAt.Remove(E.Key);
			if (S.LightGuns.bOn && ShipGuns::IsStream(E.Key))
			{
				S.LightGuns.Stop(E.Key, RealT);
			}
			// (a barrel of a wing, or a gun of a gunner's mount: the take goes on while any of its guns still fires, and
			// stops with the last)
			int32 StopKey = E.Key;
			int32 Wing = 0;
			if (WingOf.RemoveAndCopyValue(E.Key, Wing))
			{
				int32& Live = WingLive.FindOrAdd(Wing);
				Live = FMath::Max(0, Live - 1);
				if (Live > 0)
				{
					break;
				}
				WingLive.Remove(Wing);
				GunHeardAt.Remove(Wing);
				StopKey = Wing;
			}
			// The burst heard stops with the gun (Brian 11-20 14:20Z: "after the bomber crew bails out, they can't keep
			// shooting"): a take still playing is faded out at once, not left to run to its end after the trigger is up.
			TArray<TWeakObjectPtr<UAudioComponent>> Playing;
			GunTakes.MultiFind(StopKey, Playing);
			const UAudioComponent* Heard = nullptr;
			for (const TWeakObjectPtr<UAudioComponent>& Take : Playing)
			{
				if (Take.IsValid())
				{
					Heard = Take->IsPlaying() ? Take.Get() : Heard;
					Take->FadeOut(0.08f, 0.0f);
				}
			}
			GunTakes.Remove(StopKey);
			GunRings(StopKey, Heard); // (row "armsound": and dies away with its last rounds, where it was only cut off)
			break;
		}
		case AirShow::FxKind::Hit:
		{
			MarkStrike(E); // (kept on the aircraft it struck, and laid on its skin while it is near: AirBattleMarks.cpp)
			if (FBattleEffects* Kit = KitAt(At))
			{
				// (with the row flyOilFilm, what the rounds found there, fuel, oil, coolant or skin: the kit's spray at the hit,
				// air_hit.spurt; off, no Part and the call as it always was)
				AirParts::AirHit(Kit, Now, At, WorldVector(E.Normal.X, E.Normal.Y, E.Normal.Z).GetSafeNormal(), WorldVector(E.Vel.X, E.Vel.Y, E.Vel.Z), AirParts::Wide(E.What),
					S.OilFilmOn == 1 ? AirParts::Wide(E.Part) : FString());
			}
			// Rounds striking a plane, heard near the eye (mix.json air.roundsHit: within `within` metres, no closer together
			// than `every`). A strike on the ridden aircraft is heard at the eye, unplaced, as its own guns are. Until the
			// mix names its takes (round seven's hits, when Brian has marked them) this is silent.
			const TSharedPtr<FJsonObject> Hits = AirParts::MixObject(Mix, TEXT("air.roundsHit"));
			if (Hits.IsValid() && (HitHeardAt < 0.0 || RealT - HitHeardAt >= AirParts::MixNumber(Mix, TEXT("air.roundsHit.every"), 0.08))
			    && FVector::Dist(At, Listener) < AirParts::MixNumber(Mix, TEXT("air.roundsHit.within"), 60.0) * U)
			{
				// (row "armsound": one of its ten takes, and none for a round into the ground or the sea, which strikes no metal)
				const int32 Roll = FMath::RandRange(0, S.Arms.bOn ? 2519 : 11);
				const FString Take = S.Arms.bOn && (E.Text == "ground" || E.Text == "water") ? FString() : AirParts::MixTake(Hits, TEXT("takes"), Roll);
				if (!Take.IsEmpty())
				{
					HitHeardAt = RealT;
					bool bOwn = false;
					if (S.bClose)
					{
						for (const AirShow::PlaneOut& P : S.Show.Planes())
						{
							if (P.Key == S.Subject.Plane)
							{
								bOwn = FVector::Dist(At, World(P.At.X, P.At.Y, P.At.Z)) < P.Span * 0.75 * U;
								break;
							}
						}
					}
					if (bOwn)
					{
						SoundAtEye(*Take, 1.0f, 0.0f, false, 4.0f);
					}
					else
					{
						Sound(*Take, At, TEXT("air_guns"), 1.0f, 0.0f, 0.0f, 0.0f, 3.0f);
					}
				}
			}
			break;
		}
		case AirShow::FxKind::TrailStart:
		{
			// (the scene's room for trails, S.Trails: 24 on the newer kit, 10 on an older; a burning aircraft's own
			// trail first, taking the place of the oldest piece's when the room is full)
			// (in the kit for its height where it starts: over the clouds' base the air's, under it the ground's)
			int PutOut = 0;
			FBattleEffects* const Kit = KitAt(At);
			if (Kit && S.Trails.Start(E.Key, E.Text == "piece" || E.What == "streak", PutOut))
			{
				if (PutOut != 0)
				{
					FTrailOn Out;
					if (TrailKits.RemoveAndCopyValue(PutOut, Out) && Out.Kit)
					{
						Out.Kit->TrailStop(PutOut);
						if (Out.From)
						{
							Out.Kit->TrailTell(*Out.From, PutOut);
						}
					}
				}
				FTrailOn On;
				On.Kit = Kit;
				On.Kind = AirParts::Wide(E.What);
				On.Span = static_cast<float>(E.Size);
				On.KindT = Now;
				if (const FTrailOn* Was = TrailKits.Find(E.Key))
				{
					// (lit again while it burns: its kind's own start kept, the same kind going on at its full look; in
					// the kit it is already in, with the base's 50 m either side)
					On.Kit = KitAt(At, Was->Kit);
					if (Was->Kind == On.Kind)
					{
						On.KindT = Was->KindT;
					}
					On.From = Was->From;
					if (Was->Kit && Was->Kit != On.Kit)
					{
						FTrailOn Before = *Was;
						if (HandTrail(Before, *On.Kit, Now, E.Key, At, WorldVector(E.Vel.X, E.Vel.Y, E.Vel.Z)))
						{
							On.Kit = Before.Kit; // (the start below finds it lit there, and only changes its kind)
							On.From = Before.From;
						}
						else
						{
							Was->Kit->TrailStop(E.Key, true);
							On.From = nullptr;
						}
					}
				}
				TrailKits.Add(E.Key, On);
				AirParts::TrailStart(On.Kit, On.KindT, E.Key, At, WorldVector(E.Vel.X, E.Vel.Y, E.Vel.Z), On.Kind, On.Span);
				if (On.KindT < Now)
				{
					On.Kit->TrailMove(Now, E.Key, At, WorldVector(E.Vel.X, E.Vel.Y, E.Vel.Z));
				}
			}
			break;
		}
		case AirShow::FxKind::TrailMove:
			if (S.Trails.On(E.Key))
			{
				if (FTrailOn* On = TrailKits.Find(E.Key))
				{
					const FVector Velocity = WorldVector(E.Vel.X, E.Vel.Y, E.Vel.Z);
					FBattleEffects* const Kit = KitAt(At, On->Kit);
					if (Kit && Kit != On->Kit)
					{
						// (passing the clouds' base: it goes on in the other kit, and what it has left in the air fades
						// where it is; joined to it, or else started there as of when its kind began, so it carries on at
						// its full look and does not light again, and laid on from here)
						if (!HandTrail(*On, *Kit, Now, E.Key, At, Velocity))
						{
							if (On->Kit)
							{
								On->Kit->TrailStop(E.Key, true);
							}
							On->Kit = Kit;
							On->From = nullptr;
							AirParts::TrailStart(Kit, On->KindT, E.Key, At, Velocity, On->Kind, On->Span);
							Kit->TrailMove(Now, E.Key, At, Velocity);
						}
					}
					else if (On->Kit)
					{
						SmokeWhole(*On->Kit, E.Key, Now, On->KindT, At, Velocity);
						On->Kit->TrailMove(Now, E.Key, At, Velocity);
						if (On->From)
						{
							On->Kit->TrailTell(*On->From, E.Key);
						}
					}
				}
			}
			break;
		case AirShow::FxKind::TrailStop:
		{
			FTrailOn On;
			const bool bKept = TrailKits.RemoveAndCopyValue(E.Key, On);
			if (S.Trails.Stop(E.Key) && bKept && On.Kit)
			{
				On.Kit->TrailStop(E.Key);
				if (On.From)
				{
					On.Kit->TrailTell(*On.From, E.Key);
				}
			}
			break;
		}
		case AirShow::FxKind::ShipGun:
		{
			// A ship's heavy gun fired (ShipGuns: its shell's burst, or its splash ahead of a torpedo plane, follows when
			// it gets there). The flash and smoke along the bore at her deck (muzzle.ship_aa, a main battery's gun
			// muzzle.ship_main: no dust ring, as the guns stand over the sea), and the boom: the mix's flak firing take,
			// after the flash by the distance (none within 150 m, at most 3 s), no closer together than its soundEvery.
			if (Stage)
			{
				Stage->CrewFires(E.Key, S.BattleT + 6.0); // (her crews serve her light guns with it)
			}
			const FVector ShipAim = World(E.Aim.X, E.Aim.Y, E.Aim.Z);
			FVector ShipMuzzle = At, ShipBore = (ShipAim - At).GetSafeNormal();
			bool bShipHolds = false; // (the row "flyShipSideGuns": the gun it is fired from is not laid on the aircraft yet)
			if (Stage)
			{
				Stage->HeavyRound(E.Key, E.Size, ShipAim, S.Show.AirNow(), ShipMuzzle, ShipBore, bShipHolds);
			}
			if (bShipHolds)
			{
				break;
			}
			if (FBattleEffects* Kit = GroundKit())
			{
				Kit->Muzzle(ShipMuzzle, ShipBore.IsNearlyZero() ? FVector::UpVector : ShipBore, E.Size >= 200.0 ? TEXT("ship_main") : TEXT("ship_aa"), TEXT("water"));
			}
			const TSharedPtr<FJsonObject> Flak = AirParts::MixObject(Mix, TEXT("air.flak"));
			const double Every = AirParts::MixNumber(Mix, TEXT("air.flak.soundEvery"), 0.6);
			if (RealT - ShipGunHeardAt >= Every)
			{
				ShipGunHeardAt = RealT;
				const double Metres = FVector::Dist(At, Listener) / U;
				const float After = Metres < 150.0 ? 0.0f : static_cast<float>(FMath::Min(3.0, Metres / 343.0));
				const FString Boom = AirParts::MixTake(Flak, TEXT("fire"), 0);
				FString Family;
				if (!Flak.IsValid() || !Flak->TryGetStringField(TEXT("fireFamily"), Family) || Family.IsEmpty())
				{
					Family = TEXT("big_guns");
				}
				Sound(Boom.IsEmpty() ? TEXT("flak_heavy_fire_01") : *Boom, At, *Family, 1.0f, After);
			}
			break;
		}
		case AirShow::FxKind::Flak:
		{
			if (FBattleEffects* Kit = KitAt(At))
			{
				Kit->AirFlak(Now, At, AirParts::Wide(E.What));
			}
			// Flak heard when it is seen (handoff 10, gap 6): the burst at its point, after the flash by the distance
			// over the speed of sound (none within 150 m, at most 3 s), no closer together than the mix's soundEvery.
			const double Every = AirParts::MixNumber(Mix, TEXT("air.flak.soundEvery"), 0.6);
			const double Metres = FVector::Dist(At, Listener) / U;
			// (a burst close to the eye, mix.json air.closeView.closeFlak: a real close blast in place of the far burst,
			// whatever the view; within 20 m a big moment by big.alsoWhenCloserThan. It is always heard: soundEvery keeps
			// only the bursts farther off from crowding, never the one beside the eye)
			const TSharedPtr<FJsonObject> Close = AirParts::MixObject(Mix, TEXT("air.closeView.closeFlak"));
			FString CloseTake;
			const bool bCloseBurst = Close.IsValid() && Metres < AirParts::MixNumber(Mix, TEXT("air.closeView.closeFlak.within"), 100.0)
				&& Close->TryGetStringField(TEXT("take"), CloseTake) && SoundOf(*CloseTake);
			if (bCloseBurst || RealT - FlakHeardAt >= Every)
			{
				FlakHeardAt = RealT;
				const float After = Metres < 150.0 ? 0.0f : static_cast<float>(FMath::Min(3.0, Metres / 343.0));
				const FString Burst = bCloseBurst ? CloseTake : AirParts::MixTake(AirParts::MixObject(Mix, TEXT("air.flak")), TEXT("burst"), static_cast<int32>(RealT * 7.0));
				Sound(Burst.IsEmpty() ? TEXT("flak_burst_01") : *Burst, At, TEXT("explosions"), 1.0f, After);
			}
			break;
		}
		case AirShow::FxKind::Fall:
			// (row "armsound", air.collide: two aircraft run into each other, one crash for the pair, where they touch)
			if (S.Arms.Crashes(E.Text, RealT) && SoundDeep(&S.Arms.Collide, At, TEXT("aircraft")))
			{
				S.Arms.CollidedAt = RealT;
			}
			// The debris row (the art director, 04:40Z; the effects kit's AirFall): blown apart, every piece at once
			// round the kit's short torn fireball; burning or spinning, pieces shed over the fall. Only while the
			// pieces already falling leave the kit room (S.Debris): past that the blast below keeps the older flame.
			// (in the kit for the height where the fall begins, as its trail)
			// A pilot hit or a glide down goes down whole: no pieces shed (the air thread's ways down, Text the way).
			if (E.Text == "pilot" || E.Text == "glide")
			{
				break;
			}
			if (FBattleEffects* const Kit = KitAt(At))
			{
				if (AirParts::HasAirFall(Kit) && S.Debris.Take(Now, E))
				{
					if (S.Show.FallLooks())
					{
						// (Varied shoot-downs, flyFallLooks: the way down the battle ruled, not one of three. A wing, the tail, a
						// break-up, struck or a collision throws its own burst of torn panels and sheds a few more as it falls
						// (air_debris.ways; the big pieces are the flight core's); blown up, its fireball, hang and fuel streaks
						// by its look, bigger with the bombs aboard; burning or spinning, as before)
						const bool bWay = E.Text == "wing" || E.Text == "tail" || E.Text == "breakup" || E.Text == "struck" || E.Text == "collide";
						AirParts::AirFallLook(Kit, Now, E.Key, At, WorldVector(E.Vel.X, E.Vel.Y, E.Vel.Z), AirParts::Wide(bWay ? E.Text : E.What), static_cast<float>(E.Size),
							World(0.0, 0.0, E.Deck).Z, E.Nth, E.Part == "bay");
						if (!bWay && E.What == "explode")
						{
							BlastsTaken.Add(E.Key);
						}
						else if (E.What == "explode")
						{
							// (broken up or cut in two: the core's big pieces fall from here and the model is gone, so its
							// burst of panels is all the row throws)
							AirParts::AirFallStop(Kit, E.Key);
						}
						else
						{
							FallsOn.Add(E.Key, Kit);
						}
					}
					else
					{
						AirParts::AirFall(Kit, Now, E.Key, At, WorldVector(E.Vel.X, E.Vel.Y, E.Vel.Z), AirParts::Wide(E.What), static_cast<float>(E.Size), World(0.0, 0.0, E.Deck).Z);
						if (E.What == "explode")
						{
							BlastsTaken.Add(E.Key);
						}
						else
						{
							FallsOn.Add(E.Key, Kit);
						}
					}
				}
			}
			break;
		case AirShow::FxKind::FallMove:
			if (FBattleEffects* const* Kit = FallsOn.Find(E.Key))
			{
				if (E.Deck < 0.0)
				{
					// (down a hole and under the deck: the row, told the deck, sheds no more)
					AirParts::AirFallStop(*Kit, E.Key);
					FallsOn.Remove(E.Key);
				}
				else
				{
					AirParts::AirFallMove(*Kit, Now, E.Key, At, WorldVector(E.Vel.X, E.Vel.Y, E.Vel.Z));
				}
			}
			break;
		case AirShow::FxKind::FallStop:
		{
			FBattleEffects* Kit = nullptr;
			if (FallsOn.RemoveAndCopyValue(E.Key, Kit) && Kit)
			{
				AirParts::AirFallStop(Kit, E.Key);
			}
			break;
		}
		case AirShow::FxKind::Tear:
			// (the row "flyCrashes", AIR-SCENE.md item 199: two aircraft tearing at one another: sheets of skin, dust and a torn
			// tank's petrol all along what gives, not at one point of it)
			if (FBattleEffects* const Kit = KitAt(At))
			{
				const FVector Off = WorldVector(E.Normal.X, E.Normal.Y, E.Normal.Z).GetSafeNormal(), Way = WorldVector(E.Vel.X, E.Vel.Y, E.Vel.Z);
				for (int32 Nth = -1; Nth <= 1; ++Nth)
				{
					AirParts::AirHit(Kit, Now, At + Way.GetSafeNormal() * (Nth * 0.33 * E.Size * U), Nth == 0 ? Off : (Off + FMath::VRand() * 0.8).GetSafeNormal(), Way, TEXT("tear"),
						Nth == 0 && E.Text == "wing" && S.OilFilmOn == 1 ? FString(TEXT("fuel")) : FString());
				}
			}
			break;
		case AirShow::FxKind::Blast:
		{
			// Blown apart (the art director, 03:14Z): a short torn flame streaming on with the wreck, never a ball, the
			// sparks and scraps of the hits; the pieces are the flight core's. Where the kit's AirFall took it, its
			// torn fireball and debris row are the blast, and this older flame is not laid over them.
			if (BlastsTaken.Remove(E.Key) > 0)
			{
				break;
			}
			if (FBattleEffects* const Kit = KitAt(At))
			{
				// (Varied shoot-downs, flyFallLooks: one burning that blows apart on its way down blows apart by its look,
				// as one blown up at once does, where the kit has room for its pieces; the core says so, Text "look")
				if (E.Text == "look" && AirParts::HasAirFall(Kit))
				{
					AirShow::Fx Blown = E;
					Blown.What = "explode";
					if (S.Debris.Take(Now, Blown))
					{
						AirParts::AirFallLook(Kit, Now, E.Key, At, WorldVector(E.Vel.X, E.Vel.Y, E.Vel.Z), TEXT("explode"), static_cast<float>(E.Size), World(0.0, 0.0, E.Deck).Z, E.Nth, false);
						break;
					}
				}
				const FVector Velocity = WorldVector(E.Vel.X, E.Vel.Y, E.Vel.Z);
				for (int32 K = 0; K < 4; ++K)
				{
					Kit->AirHit(Now, At + FMath::VRand() * E.Size * 0.2 * U, FMath::VRand(), Velocity, TEXT("cannon20"));
				}
				FTorn& Flame = Torn.AddDefaulted_GetRef();
				Flame.Key = 1 << 29 | (TornNext++ & 0xFFFF);
				Flame.At = At;
				Flame.Velocity = Velocity * 0.6;
				Flame.Until = RealT + 0.9;
				Flame.Kit = Kit;
				AirParts::TrailStart(Kit, Now, Flame.Key, At, Flame.Velocity, TEXT("fire"), static_cast<float>(E.Size));
			}
			break;
		}
		case AirShow::FxKind::Splash:
			if (FBattleEffects* Kit = GroundKit())
			{
				// (a ditching, a glide on to the sea under control: a skip and spray, never a bomb's column)
				// (flyShipFlak: the splash wall's 5-inch shells, "wall", a 105 to 127 mm shell's column)
				// (bFilmWater: an aircraft's and a 5-inch shell's by the sea battles' rows, SeaSplashRows::InTheAir)
				const std::string Filmed = S.bFilmWater ? SeaSplashRows::InTheAir(E.What, E.Size) : std::string();
				Kit->ShellOfSize(At, !Filmed.empty() ? *AirParts::Wide(Filmed) : E.What == "ditch" ? TEXT("light") : E.What == "wall" ? TEXT("how105") : E.Size >= 8.0 ? TEXT("bomb250") : E.Size >= 3.0 ? TEXT("light") : TEXT("grenade"), TEXT("water"));
				// (one that comes down alight: her petrol goes up out of the splash and burns on the sea for a minute)
				if (E.What == "plane" && E.Text == "fire")
				{
					WreckBurns(Kit, Now, E, At, TEXT("water"));
				}
			}
			break;
		case AirShow::FxKind::Crash:
			if (FBattleEffects* Kit = GroundKit())
			{
				// (a belly landing: dust thrown up, no fire)
				const bool bBelly = E.What == "belly";
				// (AIR-SCENE.md item 191; a spent shell that falls back is not one of these)
				if (E.What != "shell" && WreckBurns(Kit, Now, E, At, BombGround(E.At.X, E.At.Y)))
				{
					break;
				}
				Kit->ShellOfSize(At, !bBelly && E.Size >= 8.0 ? TEXT("bomb250") : TEXT("grenade"), TEXT("earth"));
				// (an aircraft flown into the ground, not a piece of one nor a belly landing: its fuel goes up, a rolling
				// ball 15 to 25 m across by its size, a fighter's the least and a heavy's the most, then the fire burns on.
				// The effects kit's FuelBall, the art director's head D; its velocity when the flight core gives one)
				if (E.What == "plane")
				{
					const double Across = FMath::Clamp(E.Size * 0.8, 15.0, 25.0);
					Kit->FuelBall(At, static_cast<float>(Across), WorldVector(E.Vel.X, E.Vel.Y, E.Vel.Z));
					NoteFuelBall(At, Across);
				}
				if (!bBelly && E.Size >= 8.0)
				{
					Kit->Burn(At, static_cast<float>(E.Size * 0.6), 90.0f);
				}
			}
			break;
		case AirShow::FxKind::BombHit:
		{
			// (what it strikes: the flight core knows the open sea; what the painted country has there, a town, a wood or a
			// river, its painter knows. AIR-SCENE.md item 140)
			const FString Struck = E.What == "water" ? FString(TEXT("water")) : BombGround(E.At.X, E.At.Y);
			// (one that strikes a ship, SetShipStruck: what it does to her is the stage's to draw, ShipHit in this same frame;
			// here it is only heard)
			if (FBattleEffects* Kit = E.What != "ship" ? GroundKit() : nullptr)
			{
				if (S.bFilmWater && Struck == TEXT("water"))
				{
					// (a filmed column is seen from as far off as it needs, so no far form beside it; its number is taken all the same)
					BombNext++;
					// (in a river, which the flight core takes for dry land, half of what goes up is its bed: the row river_bomb)
					const bool bRiver = S.bRiverMud && E.What != "water" && Kit == GroundFx.Get();
					Kit->ShellOfSize(At, bRiver ? FString(TEXT("river_bomb")) : AirParts::Wide(SeaSplashRows::InTheAir("bomb", E.Size)), Struck);
				}
				else
				{
					AirParts::BombBurst(Kit, Now, 1 << 28 | (BombNext++ & 0xFFFFF), At, E.Size >= 500.0 ? TEXT("bomb500") : TEXT("bomb250"), Struck);
				}
			}
			if (Stage && Stage->IsRaised() && E.What == "water")
			{
				Stage->NearMiss(At, E.Size > 0.0 ? E.Size : 250.0, Now); // (one close beside a ship shakes her)
			}
			CityStruck(Now, E.At.X, E.At.Y, E.Size > 0.0 ? E.Size : 250.0, Struck); // (row flyCityBurns; off, nothing)
			NightBomb(Now, E.At.X, E.At.Y, !E.Text.empty()); // (a raid by night: its fire bombs, and its photograph's flash; by day, nothing)
			if (Struck != TEXT("water"))
			{
				ScarLand(E.At.X, E.At.Y, E.Size > 0.0 ? E.Size : 250.0);
				// (on or beside an oil tank of the stage: it goes up, once, its ball kept for rule 13)
				if (Stage && Stage->IsRaised())
				{
					TArray<TPair<FVector, float>> Balls;
					if (Stage->BombOnOil(At, Balls) > 0)
					{
						for (const TPair<FVector, float>& Ball : Balls)
						{
							NoteFuelBall(Ball.Key, Ball.Value);
						}
					}
				}
			}
			{
				// Heard where it is seen (the mix's impacts; Brian 21 November 05:45Z, "you see and hear drop to the
				// ground"): a stick's first bomb plays bomb_stick_01 from its first blast (0.85 s into the take), so that
				// the take's blasts walk on as the stick's bombs land, one stick take at a time unless a nearer stick
				// lands; a bomb alone, and any bomb within 150 m, a crump of its own taken by the distance (impacts near,
				// middle, far). Each after its flash by the distance over the speed of sound (none within 150 m, at most 3 s).
				const double Metres = FVector::Dist(At, Listener) / U;
				const float After = Metres < 150.0 ? 0.0f : static_cast<float>(FMath::Min(3.0, Metres / 343.0));
				// (row "deepsound", air.shipHits: on a ship, the blow on her in place of the crump; off, never)
				const bool bOnShip = E.What == "ship" && SoundShipHit(E.Key, std::string(), E.Size, At);
				if (S.Alarm.bOn && E.What == "ship") // (row "shipalarm": the class of the ship struck says what is heavy for her)
				{
					for (const AirShow::Ship& Hurt : S.Show.Ships())
					{
						if (Hurt.Id == E.Key)
						{
							S.Alarm.Struck(E.Key, ShipAlarm::HeavyBlow("bomb", E.Size, Hurt.Class), RealT);
						}
					}
				}
				if (E.Text == "stick" && (RealT - StickHeardAt >= 1.5 || Metres < StickHeardMetres * 0.5))
				{
					StickHeardAt = RealT;
					StickHeardMetres = Metres;
					Sound(TEXT("bomb_stick_01"), At, TEXT("explosions"), 1.0f, After, 0.0f, 0.85f);
				}
				else if (!bOnShip && (E.Text == "one" || Metres < 150.0) && RealT - CrumpHeardAt >= 0.25)
				{
					CrumpHeardAt = RealT;
					const TCHAR* Band = Metres < 60.0 ? TEXT("impacts.near") : Metres < 150.0 ? TEXT("impacts.middle") : TEXT("impacts.far");
					const FString Take = AirParts::MixTake(AirParts::MixObject(Mix, Band), TEXT("takes"), static_cast<int32>(RealT * 7.0) + E.Key);
					Sound(Take.IsEmpty() ? TEXT("explosion_far_01") : *Take, At, TEXT("explosions"), 1.0f, After);
				}
			}
			break;
		}
		case AirShow::FxKind::Sound:
		{
			// The event's cue at its point (handoff section 3), a far take for a blast past the explosions' farTakesFrom.
			FString Name = AirParts::Wide(E.What);
			FName Family = TEXT("aircraft");
			// (a falling bomb's rush near the eye, the mix's impacts.incoming.bomb, timed by the flight core to end at
			// its landing: only at the battle's own pace, for at x10 the bomb is down long before the take is out. The
			// clock now holds the player's pace while the strike is on, before the formations meet and on the way home
			// too, so it is muted only when the last step ran fast)
			// (real time is the x1 button, or with the slower pace on the x2: AirDesk::Clock::AtRealTime, row airRealPace)
			if (Name == TEXT("bomb_release") && (!S.Clock.AtRealTime() || S.Clock.Fast() || S.bFlying))
			{
				break;
			}
			if (Name == TEXT("plane_explode") || Name == TEXT("plane_down") || Name == TEXT("bomb_stick_01") || Name == TEXT("bomb_release"))
			{
				Family = TEXT("explosions");
				const double From = AirParts::MixNumber(Mix, TEXT("distance.explosions.farTakesFrom"), 150.0);
				if (Name == TEXT("plane_explode") && FVector::Dist(At, Listener) / U > From)
				{
					Name = (E.Key + static_cast<int32>(RealT)) % 2 ? TEXT("explosion_far_01") : TEXT("explosion_far_02");
				}
			}
			else if (Name == TEXT("parachute_open"))
			{
				Family = TEXT("body");
			}
			Sound(*Name, At, *Family.ToString());
			break;
		}
		case AirShow::FxKind::Dispatch:
			S.Desk.Say(E.What, E.Text, E.Side, E.Key);
			S.Ledger.Told(E.What, E.Side, E.Key);
			break;
		case AirShow::FxKind::ShipHit:
			if (Stage)
			{
				// (row flyShipFilm: a torpedo's column on the side its track came from; else 0, the side her look draws)
				const FString Strike = AirParts::Wide(E.What);
				Stage->Hit(E.Key, Strike, Now, FString(), ShipStruckSide(E.Key, Strike));
				FVector Struck = At;
				Stage->ShipAt(E.Key, Struck);
				S.Alarm.Struck(E.Key, E.What == "torpedo", RealT); // (row "shipalarm")
				SoundShipHit(E.Key, E.What, 0.0, Struck); // (row "deepsound": a torpedo's blow, or a bomb's not heard above; off, nothing)
			}
			break;
		case AirShow::FxKind::ShipSunk:
			if (Stage)
			{
				Stage->Sink(E.Key, AirParts::Wide(E.What), E.Size >= 1.0, Now);
				FVector Lies = At;
				Stage->ShipAt(E.Key, Lies);
				if (S.Alarm.bOn) // (row "shipalarm")
				{
					S.AlarmSinking.insert(E.Key);
					if (E.What == "explode" || E.What == "break")
					{
						S.Alarm.Lost(E.Key); // (no one is left to sound it)
					}
				}
				if (SoundDeep(S.Deep.BlowUpFor(E.What), Lies, TEXT("explosions"))) // (row "deepsound": her magazine, or her back breaking; off, nothing)
				{
					SoundDeep(S.Deep.Shed("blowUp", RealT), Lies, TEXT("explosions")); // (and the pieces of her, coming down)
				}
			}
			if (ShipRealT < 0.0)
			{
				ShipRealT = RealT;
				FirstSunk = E.Key;
			}
			break;
		case AirShow::FxKind::Smoke:
			if (FBattleEffects* Kit = GroundKit())
			{
				Kit->Burn(At, 40.0f, 900.0f);
			}
			break;
		case AirShow::FxKind::MarkHit:
		case AirShow::FxKind::MarkGun:
			PlayTroops(E); // (release 2: a hit on the column under a raid on troops, its flak firing back: AirBattleTroops.cpp)
			break;
		}
	}
	S.Show.Effects.clear();
	CityFires(Now); // (row flyCityBurns: the fires whose moment has come; off, none)
}

void AAirBattle::Iris(double Stops)
{
	// (AIR-SCENE.md item 163: the lens opened as the eye that rides the bombs down goes under a deck, and as it was again
	// once that shot is over)
	FAirBattleState& S = *State;
	if (!Eye || (Stops <= 0.0 && !S.bIris))
	{
		return;
	}
	FPostProcessSettings& Look = Eye->GetCameraComponent()->PostProcessSettings;
	if (!S.bIris)
	{
		S.IrisWas = Look.AutoExposureBias;
		S.bIrisHad = Look.bOverride_AutoExposureBias;
		S.bIris = true;
	}
	if (Stops <= 0.0)
	{
		Look.AutoExposureBias = S.IrisWas;
		Look.bOverride_AutoExposureBias = S.bIrisHad;
		S.bIris = false;
		return;
	}
	Look.bOverride_AutoExposureBias = true;
	Look.AutoExposureBias = (S.bIrisHad ? S.IrisWas : 0.0f) + static_cast<float>(Stops);
}

bool AAirBattle::BombEyeAim(double Real)
{
	// The bomb run watched (release 2, row flyBombEye; AirDesk::BombEye says where the eye stands and looks). Only on
	// the strategy camera, never in the flyover, a picture run or the timing eye; his own camera once it is on (a group
	// picked or let go, the close view, a drag or the wheel) gives it up for the battle, and the strategy camera starts
	// afresh, as after the flyover. A group already in his hand as it starts is no hand on the camera; a zoom still on
	// its way, it waits for it.
	FAirBattleState& S = *State;
	UCameraComponent* Lens = Eye->GetCameraComponent();
	// (the row flyCityBurns: the last look back at the burning city is laid the same way; the two are never on together)
	const bool bLookBack = S.LookBack.On();
	// (the row flyShipFilm: the attacks on ships, the same way again)
	const bool bShips = !bLookBack && S.ShipFilm.On();
	// (the row flyBailFilm: a crew that bails out, the same way again)
	const bool bCrew = !bLookBack && !bShips && S.BailFilm.On();
	// (the row flyClashFilm: the first attack, the same way again)
	const bool bClash = !bLookBack && !bShips && !bCrew && S.ClashFilm.On();
	// (the row flyCrashFilm: a collision, the same way again)
	const bool bCrash = !bLookBack && !bShips && !bCrew && !bClash && S.CrashFilm.On();
	// (the row flyRoam: about the battle while his hands are off, the same way again; it gives way to all of them, and to the bombs)
	const bool bRoams = !bLookBack && !bShips && !bCrew && !bClash && !bCrash && S.Roam.On() && S.BombEye.Now().What == AirDesk::BombEye::Part::None;
	// (the row flyLastShot: the battle over, the last of them all the same way: LastLook ends every other as it begins)
	const bool bLast = S.LastShot.On();
	const AirDesk::BombEye::Shot& Shot = bLast ? S.LastShot.Now() : bLookBack ? S.LookBack.Now() : bShips ? S.ShipFilm.Now() : bCrew ? S.BailFilm.Now() : bClash ? S.ClashFilm.Now() : bCrash ? S.CrashFilm.Now() : bRoams ? S.Roam.Now() : S.BombEye.Now();
	const FVector Asked(Distance, Yaw, Pitch);
	const bool bHis = S.bClose || S.bFlying || !ShotFolder.IsEmpty() || TimeEyeKey >= 0
		|| (bBombEyeOn && (S.Hand != S.BombEyeHand || S.ZoomWant >= 0.0 || !Asked.Equals(BombEyeAsked, 1e-3)));
	if (!bBombEyeOn && !bHis && S.ZoomWant >= 0.0)
	{
		return false;
	}
	if (Shot.What == AirDesk::BombEye::Part::None || bHis)
	{
		if (bHis && bLast)
		{
			S.LastShot.GiveUp();
			UE_LOG(LogTheater, Display, TEXT("Air battle: the last shot given up after %.1f real s: the camera is his."), S.LastShot.Shown);
		}
		else if (bHis && bLookBack)
		{
			S.LookBack.GiveUp();
			UE_LOG(LogTheater, Display, TEXT("Air battle: the last look back given up: the camera is his."));
		}
		else if (bHis && bShips)
		{
			S.ShipFilm.GiveUp();
			UE_LOG(LogTheater, Display, TEXT("Air battle: the attacks on ships, filmed: given up, the camera is his."));
		}
		else if (bHis && bCrew)
		{
			S.BailFilm.GiveUp();
			UE_LOG(LogTheater, Display, TEXT("Air battle: a crew bails out, filmed: given up, the camera is his."));
		}
		else if (bHis && bClash)
		{
			S.ClashFilm.GiveUp();
			UE_LOG(LogTheater, Display, TEXT("Air battle: the first attack, filmed: given up, the camera is his."));
		}
		else if (bHis && bCrash)
		{
			S.CrashFilm.GiveUp();
			UE_LOG(LogTheater, Display, TEXT("Air battle: a collision, filmed: given up, the camera is his."));
		}
		else if (bHis && bRoams)
		{
			S.Roam.GiveUp();
			UE_LOG(LogTheater, Display, TEXT("Air battle: the camera about the battle: given up, the camera is his."));
		}
		else if (bHis && Shot.What != AirDesk::BombEye::Part::None)
		{
			S.BombEye.GiveUp();
			UE_LOG(LogTheater, Display, TEXT("Air battle: the bomb run's eye given up: the camera is his."));
		}
		Iris(0.0);
		if (bBombEyeOn)
		{
			bBombEyeOn = false;
			bLookSet = false;
			AirParts::TellCut(GetWorld());
		}
		return false;
	}
	if (!bBombEyeOn && !bLast && !bLookBack && !bShips && !bCrew && !bClash && !bCrash && !bRoams)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the bomb run's eye on group %d, bomber %d."), S.BombEye.Box(), Shot.Plane);
	}
	const double U = UnitsPerMetre;
	FVector Where = World(Shot.Eye.X, Shot.Eye.Y, Shot.Eye.Z);
	const FVector Look = World(Shot.Look.X, Shot.Look.Y, Shot.Look.Z);
	if (Stage && Stage->IsRaised())
	{
		Where.Z = FMath::Max(Where.Z, Stage->GroundZ(Where) + Shot.OverGround * U); // (60 m, but for the row flyShipFilm's)
	}
	// (the camera rules' 13: never within twice a fuel ball's width in its first 2 s; it stands off along the line from it)
	for (const FFuelBallNear& Ball : BallsNear)
	{
		const FVector Off = Where - Ball.At;
		if (Off.Size() < Ball.Reach)
		{
			Where = Ball.At + (Off.IsNearlyZero() ? FVector::UpVector : Off.GetSafeNormal()) * (Ball.Reach * 1.05);
		}
	}
	const bool bCut = Shot.bCut || !bBombEyeOn;
	if (bCut)
	{
		AirParts::TellCut(GetWorld());
	}
	const FRotator Facing = (Look - Where).Rotation();
	BombEyeFacing = bCut ? Facing : FMath::RInterpTo(BombEyeFacing, Facing, static_cast<float>(Real), 8.0f);
	Eye->SetActorLocationAndRotation(Where, BombEyeFacing);
	Lens->SetFieldOfView(static_cast<float>(Shot.Lens));
	Lens->PostProcessSettings.bOverride_MotionBlurAmount = true;
	Lens->PostProcessSettings.MotionBlurAmount = 0.0f;
	Iris(Shot.Stops);
	BombEyeAsked = Asked;
	S.BombEyeHand = S.Hand;
	bBombEyeOn = true;
	return true;
}

void AAirBattle::AimEye(double Real)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_AimEye);
	THEATER_SPEED_SCOPE(AirEye);
	if (!Eye)
	{
		return;
	}
	FAirBattleState& S = *State;
	const double U = UnitsPerMetre;
	UCameraComponent* Lens = Eye->GetCameraComponent();
	if (S.bIris && S.BombEye.Now().What != AirDesk::BombEye::Part::Fall)
	{
		Iris(0.0); // (the bombs' ride is over: the lens as it was before anything is aimed)
	}
	// The flyover before the battle: its shots, each eye kept 60 m over the ground; then the glide (below, after the
	// strategy camera has found its place).
	if (S.bFlying && S.GlideT < 0.0)
	{
		S.FlyT = S.Fly.Clock(S.FlyT, Real, HomeMaking(), S.FlyWaited);
		if (S.FlyT < S.Fly.Length() || FilmCuts()) // (the row "flyStraightIn": its last pose kept while it goes dark)
		{
			const AirDesk::Flyover::Shot Shot = S.Fly.At(S.FlyT, S.Show.Groups(), S.Show.Planes());
			FVector FlyEye = World(Shot.Eye.X, Shot.Eye.Y, Shot.Eye.Z);
			const FVector FlyLook = World(Shot.Look.X, Shot.Look.Y, Shot.Look.Z);
			if (Stage && Stage->IsRaised())
			{
				FlyEye.Z = FMath::Max(FlyEye.Z, Stage->GroundZ(FlyEye) + 60.0 * U);
			}
			FlyEye.Z = FMath::Max(FlyEye.Z, 40.0 * U);
			Lens->SetFieldOfView(static_cast<float>(Shot.Wide)); // (Flyover::Lens, but for the grand opening's second shot)
			Lens->PostProcessSettings.MotionBlurAmount = 0.0f;
			if (S.Fly.IsGrand() && S.FlyWide != Shot.Wide)
			{
				// (the grand opening's cuts, told: each of its shots has a lens of its own, and what was near the eye in the
				// last picture is nowhere in this one)
				if (S.FlyWide > 0.0) AirParts::TellCut(GetWorld());
				S.FlyWide = Shot.Wide;
			}
			S.GlideEye = FlyEye;
			S.GlideFacing = (FlyLook - FlyEye).Rotation();
			Eye->SetActorLocationAndRotation(S.GlideEye, S.GlideFacing);
			return;
		}
		S.GlideT = 0.0;
		S.GlideLong = 2.5;
		bLookSet = false;
	}
	// The close view (handoff 10, gap 1): it rides a plane of the group in hand, or with none in hand the busiest fighter
	// near the middle of the picture; a fall, a straggle or a limp cuts to the next, never a swoop. (Not while the
	// flyover's glide runs, which is at this function's end: a ride asked for during the flyover, a C pressed while the
	// battle loaded or a ride picture come due, starts when the glide is done. The cloud pre-check's catch, 17:05Z.)
	// (the row "flyLockOn", Brian's item 25: an aircraft clicked, the eye on a boom about it, dragged round it and zoomed
	// by the wheel: AirBattleCamera.cpp, AimLock. Off, LockKey is never set)
	if (S.LockKey >= 0 && !S.bFlying && !S.bClose && AimLock(Real))
	{
		return;
	}
	if (S.bClose && !S.bFlying)
	{
		const std::vector<AirShow::PlaneOut>& Out = S.Show.Planes();
		// (the row "flyFollowKeep", Brian's item 13: the squadron the close view rides from his hand, or the one he follows,
		// is his choice from then on, as one he rode by its tag is; off, as it was)
		if (S.bFollowKeep && S.RideGroup < 0)
		{
			const int Pin = !S.Hand.empty() ? S.Hand.front() : S.Watch;
			if (Pin >= 0 && !AirDesk::RideLine(Out, Pin).empty())
			{
				S.RideGroup = Pin;
			}
		}
		auto Find = [&Out](int Key) -> const AirShow::PlaneOut*
		{
			for (const AirShow::PlaneOut& P : Out)
			{
				if (P.Key == Key)
				{
					return &P;
				}
			}
			return nullptr;
		};
		const AirShow::PlaneOut* Rider = Find(S.Subject.Plane);
		S.Subject.Since += Real * S.Board.Scale;
		const bool bLost = !Rider || !Rider->bShown || Rider->bFalling || Rider->bOnGround;
		// (a squadron he chose to ride is kept to: the picture changes only at his step, or as its aircraft go down)
		const bool bStale = S.Hand.empty() && S.RideGroup < 0 && S.Subject.Since > 10.0;
		// (the camera rules' 13: the eye within twice a fuel ball's width in its first 2 s is cut on its flash, to an
		// aircraft whose eye stands clear of every such ball: a fighter's eye is 23 m from it, a heavy's two spans)
		const bool bBall = !CloseEye.IsZero() && BallsNear.Num() > 0 && IntoFuelBall(CloseEye) > 0.0;
		auto RideClear = [this](const AirShow::PlaneOut& P)
		{
			return BallsNear.Num() == 0 || IntoFuelBall(World(P.At.X, P.At.Y, P.At.Z), (P.bFighter ? 23.0 : 2.0 * FMath::Max(12.0, P.Span)) * UnitsPerMetre) <= 0.0;
		};
		if (bBall)
		{
			++BallCuts;
			UE_LOG(LogTheater, Display, TEXT("Air battle: the close view cut on a fuel ball's flash, %.0f m inside its reach (rule 13, cut %d)."), IntoFuelBall(CloseEye) / U, BallCuts);
		}
		if (bLost || bStale || bBall)
		{
			AirDesk::Subject Next;
			// The squadron he rides (the chase view), else the group in hand: the next of its aircraft along its line
			// from the one lost, so that a fall steps on to its wingman, not back to its leader.
			const int Squadron = S.RideGroup >= 0 ? S.RideGroup : !S.Hand.empty() ? S.Hand.front() : -1;
			// (the row "flyFollowKeep": the squadron he chose kept to, AirDesk::KeepRide: the next of it clear of every ball,
			// else the one ridden kept while it flies (the eye stands off the ball); with none of it left up, the nearest
			// squadron of its side and kind, said on the screen. Before, a ball in the way or its last aircraft left the
			// view to any aircraft of his side, the plate still naming his squadron. Off, as it was)
			bool bKept = false;
			if (Squadron >= 0 && S.bFollowKeep)
			{
				std::vector<int> Unclear;
				for (const AirShow::PlaneOut& P : Out)
				{
					if (P.Group == Squadron && !RideClear(P))
					{
						Unclear.push_back(P.Key);
					}
				}
				const AirDesk::RideKept Kept = AirDesk::KeepRide(Out, Squadron, S.Subject.Plane, bLost, Unclear);
				if (Kept.bStay)
				{
					bKept = true;
					S.Subject.Since = 0.0;
				}
				else if (Kept.Plane >= 0)
				{
					bKept = true;
					Next.Plane = Kept.Plane;
					const AirShow::PlaneOut* Then = Find(Kept.Plane);
					Next.Other = Then ? Then->Target : -1;
				}
				else if (Squadron == S.RideGroup)
				{
					int32 Plane = -1;
					S.RideGroup = FollowOn(Squadron, Plane);
					if (Plane >= 0)
					{
						bKept = true;
						Next.Plane = Plane;
						const AirShow::PlaneOut* Then = Find(Plane);
						Next.Other = Then ? Then->Target : -1;
					}
				}
			}
			else if (Squadron >= 0)
			{
				const int Key = AirDesk::RideStep(Out, Squadron, S.Subject.Plane, 1);
				const AirShow::PlaneOut* Then = Key >= 0 ? Find(Key) : nullptr;
				if (Key >= 0 && Key != S.Subject.Plane && (!Then || RideClear(*Then)))
				{
					Next.Plane = Key;
					Next.Other = Then ? Then->Target : -1;
				}
				else if (Key < 0)
				{
					S.RideGroup = -1; // (none of the squadron left up: the view picks the fight again)
				}
			}
			if (Next.Plane < 0 && !bKept)
			{
				// (his own side's aircraft first: the picture rides with his men; the other side's when his have none up,
				// or when a picture run's ride asks for theirs)
				std::vector<AirShow::PlaneOut> Ours;
				for (const AirShow::PlaneOut& P : Out)
				{
					if ((P.Side == S.Desk.MySideIndex()) != bRideOther && RideClear(P))
					{
						Ours.push_back(P);
					}
				}
				RideTypeOnly(Ours); // (development only, -TheaterAirRideType: nothing without the word)
				// (a fighter closing on what it fights, so that is in the picture too; on a bomber, one coming at it
				// head-on most of all: Brian on the Bremen film, "where are the german fighters?")
				Next = AirDesk::ChooseRide(Ours, Out, S.Show.Eye, bLost ? -1 : S.Subject.Plane);
				if (Next.Plane < 0 && !bLost && (Rider->Side == S.Desk.MySideIndex()) != bRideOther)
				{
					S.Subject.Since = 0.0; // (his only aircraft up: the picture stays with it)
				}
				else if (Next.Plane < 0)
				{
					Next = AirDesk::Choose(Out, std::vector<int>(), S.Show.Eye, bLost ? -1 : S.Subject.Plane);
				}
			}
			if (Next.Plane >= 0)
			{
				S.Subject = Next;
				Rider = Find(Next.Plane);
				CloseEye = FVector::ZeroVector; // (a cut: no swoop from the last)
			}
		}
		if (Rider)
		{
			// (the art director's rules from the first Mac run: the ridden aircraft always in the picture and seen from
			// behind, the horizon never rolled past 15 degrees, little blur)
			const FQuat Attitude = FRotator(Rider->Pitch, Rider->Heading, Rider->Bank).Quaternion();
			const FVector Ahead = Attitude.GetForwardVector();
			const FVector Body = World(Rider->At.X, Rider->At.Y, Rider->At.Z);
			const AirShow::PlaneOut* Foe = Find(Rider->Target >= 0 ? Rider->Target : S.Subject.Other);
			// The way the eye trails: the aircraft's path, eased over a third of a second so that a jink or a snap roll
			// does not whip the picture round. The eye is set at its place from the aircraft each frame (never eased
			// toward it), so a fast aircraft does not draw away from it, nor a turning one swing past it.
			const bool bCut = CloseEye.IsZero();
			if (bCut)
			{
				// (a cut from one aircraft to the next can be shorter than the sky's cut, SkyCut: in a formation, 30 m)
				AirParts::TellCut(GetWorld());
			}
			CloseAhead = bCut || CloseAhead.IsNearlyZero() ? Ahead : (CloseAhead + (Ahead - CloseAhead) * AirParts::Smooth(Real, 0.33)).GetSafeNormal();
			FVector Flat(CloseAhead.X, CloseAhead.Y, 0.0);
			Flat = Flat.IsNearlyZero() ? FVector(Ahead.X, Ahead.Y, 0.0).GetSafeNormal() : Flat.GetSafeNormal();
			const FVector FlatRight = FVector::CrossProduct(FVector::UpVector, Flat).GetSafeNormal();
			FVector Want, Look, AceMarks, AceOut;
			if (Rider->Key == AceEyeKey && AceMarksAt(Rider->Key, AceMarks, AceOut))
			{
				// The ace's close picture (the art director, 18:31Z 22 November: "one close frame"): 8 m off his record
				// (his name and first row of marks, or a German's name and rudder bars), square to it, two metres above
				// and a metre behind, looking at it: some 20 px a mark on the Mac's screen. (A little above, as the camera
				// rules frame him: the modeller's check, 19:45Z, found a mid-set wing (the Wildcat's) or a resting
				// propeller (the Night Fighter's) hides a few slots only from dead level.)
				Want = AceMarks + AceOut * 8.0 * U + FVector::UpVector * 2.0 * U - CloseAhead * 1.0 * U;
				Look = AceMarks;
			}
			else if (!Rider->bFighter && NoseArtEye(Rider->Key, AceMarks, AceOut))
			{
				// The nose art's close picture (release 2, "-TheaterAirNoseArtEye" with the nose art on: the art director's
				// stills and the Mac's check): 9 m off her port panel, square to it, a metre and a half above, looking at it.
				Want = AceMarks + AceOut * 9.0 * U + FVector::UpVector * 1.5 * U;
				Look = AceMarks;
			}
			else if (Rider->bFighter)
			{
				// A fighter from 22 m behind along its path and 6 m above it, looking 80 m past it: the aircraft a little
				// under the middle of the picture, its back, its fin and the tops of its wings toward the eye.
				Want = Body - CloseAhead * 22.0 * U + FVector::UpVector * 6.0 * U;
				Look = Body + CloseAhead * 80.0 * U;
			}
			else
			{
				// A bomber from behind its tail and above it, a little out on the side the attack comes from, looking
				// a little past its nose: the whole bomber in the lower middle of the picture, both wingtips inside it,
				// the sky its attackers come through beyond it.
				const FVector Toward = Foe ? (World(Foe->At.X, Foe->At.Y, Foe->At.Z) - Body).GetSafeNormal() : FlatRight;
				double Hand = FVector::DotProduct(Toward, FlatRight) >= 0.0 ? 1.0 : -1.0;
				// (the strike-marks picture's eye on the side its strikes are on, and under it when they are mostly
				// underneath: from behind on the other side they were hidden, the Mac's r2f run)
				bool bUnder = false;
				if (Rider->Key == MarksEyeKey)
				{
					MarksSide(Rider->Key, Hand, bUnder);
				}
				// (the dead-engine picture's on the side of the dead engine)
				if (Rider->Key == ScrewEyeKey)
				{
					Hand = ScrewEyeHand;
				}
				// (and the engine-dies picture's)
				if (Rider->Key == DiesEyeKey)
				{
					Hand = DiesEyeHand;
				}
				const double Size = FMath::Max(12.0, Rider->Span);
				Want = Body - CloseAhead * Size * 1.8 * U + FlatRight * Hand * Size * 0.55 * U + FVector::UpVector * Size * (bUnder ? -0.3 : 0.45) * U;
				Look = Body + CloseAhead * Size * 1.2 * U;
			}
			// (rule 13 with no aircraft clear to cut to: the eye stands off the ball, along the line from it to where the
			// eye would be, at its reach and a little more, until the ball's 2 s are out: a cut in place, and one back)
			bool bOffBall = false;
			for (const FFuelBallNear& Ball : BallsNear)
			{
				const FVector Off = Want - Ball.At;
				if (Off.Size() < Ball.Reach)
				{
					Want = Ball.At + (Off.IsNearlyZero() ? -CloseAhead : Off.GetSafeNormal()) * (Ball.Reach * 1.05);
					bOffBall = true;
				}
			}
			const bool bJumped = bOffBall != bCloseOffBall;
			bCloseOffBall = bOffBall;
			if (bJumped && !bCut)
			{
				AirParts::TellCut(GetWorld());
			}
			CloseEye = Want;
			FRotator Facing = (Look - CloseEye).Rotation();
			Facing.Roll = FMath::Clamp(Rider->Bank * 0.25, -15.0, 15.0);
			CloseFacing = bCut || bJumped ? Facing : FMath::RInterpTo(CloseFacing, Facing, static_cast<float>(Real), 6.0f);
			Eye->SetActorLocationAndRotation(CloseEye, CloseFacing);
			Lens->SetFieldOfView(62.0f);
			Lens->PostProcessSettings.bOverride_MotionBlurAmount = true;
			Lens->PostProcessSettings.MotionBlurAmount = 0.12f;
			// (flying smooth, the strategy camera starts afresh when it is back, a cut: the aircraft it went with have
			// flown on meanwhile, AirDesk::Overview; only with the raid camera row on, S.bSteadyEye: off, as it was)
			if (S.Show.Smooth() && S.bSteadyEye)
			{
				bLookSet = false;
			}
			return;
		}
		S.bClose = false;
	}
	// (release 2, row flyBombEye: the bomb run watched on the strategy camera, AirDesk::BombEye; row flyCityBurns: the last
	// look back at the burning city, AirLookBack; row flyShipFilm: the attacks on ships, AirShipFilm; all off, nothing)
	if ((S.bBombEye || S.bCityBurns || S.bShipFilm) && BombEyeAim(Real))
	{
		return;
	}
	// (and the row flyBailFilm: a crew that bails out, AirBailFilm, where none of those three is on)
	if (S.bBailFilm && !S.bBombEye && !S.bCityBurns && !S.bShipFilm && BombEyeAim(Real))
	{
		return;
	}
	// (and the row flyClashFilm: the first attack, AirClashFilm, where none of those four is on)
	if (S.bClashFilm && !S.bBombEye && !S.bCityBurns && !S.bShipFilm && !S.bBailFilm && BombEyeAim(Real))
	{
		return;
	}
	// (and the row flyCrashFilm: a collision, AirCrashFilm, where none of those five is on)
	if (S.bCrashFilm && !S.bBombEye && !S.bCityBurns && !S.bShipFilm && !S.bBailFilm && !S.bClashFilm && BombEyeAim(Real))
	{
		return;
	}
	// (and the row flyRoam: about the battle while his hands are off, AirRoam, where none of those six is on)
	if (S.bRoam && !S.bBombEye && !S.bCityBurns && !S.bShipFilm && !S.bBailFilm && !S.bClashFilm && !S.bCrashFilm && BombEyeAim(Real))
	{
		return;
	}
	// (and the row flyLastShot: the battle over, AirLastShot, where none of those seven is on)
	if (S.bLastShot && !S.bRoam && !S.bBombEye && !S.bCityBurns && !S.bShipFilm && !S.bBailFilm && !S.bClashFilm && !S.bCrashFilm && BombEyeAim(Real))
	{
		return;
	}
	Lens->SetFieldOfView(55.0f);
	Lens->PostProcessSettings.MotionBlurAmount = 0.0f;
	// The strategy camera: on the group in hand, else the fight, else his own raid; turned by dragging, drawn in and out by the wheel.
	AirShow::Vec Focus(S.Board.TargetX, S.Board.TargetY, 3000.0);
	int Count = 0;
	AirShow::Vec Sum;
	std::vector<int> Picked;
	// (the row "flyFollowKeep", Brian's item 13: the squadron last clicked, his or the enemy's, kept to until he clicks
	// another or presses Esc, or it has none left up: then the nearest of its side and kind, said; a click on the sky
	// no longer takes the camera to the fight. AirBattleCamera.cpp, FollowWatch. Off, Watch is -1 and this is as it was)
	if (S.Watch >= 0)
	{
		FollowWatch();
	}
	for (const auto& Pair : S.Show.Groups())
	{
		const AirShow::Group& G = Pair.second;
		const bool bInHand = std::find(S.Hand.begin(), S.Hand.end(), G.Id) != S.Hand.end();
		const bool bWatched = S.Watch >= 0 && G.Id == S.Watch;
		if ((G.Doing == AirShow::Act::Down || G.Doing == AirShow::Act::Idle) && !bWatched)
		{
			continue;
		}
		if (S.Watch >= 0 ? bWatched : !S.Hand.empty() ? bInHand : G.Doing == AirShow::Act::Fight)
		{
			Sum = Sum + AirShow::Vec(G.X, G.Y, G.Alt);
			Picked.push_back(G.Id);
			++Count;
		}
	}
	if (Count == 0)
	{
		for (const auto& Pair : S.Show.Groups())
		{
			const AirShow::Group& G = Pair.second;
			if (G.Side == S.Desk.MySideIndex() && !G.bFighter && G.Doing != AirShow::Act::Down)
			{
				Sum = Sum + AirShow::Vec(G.X, G.Y, G.Alt);
				Picked.push_back(G.Id);
				++Count;
			}
		}
	}
	// (on the thickest crowd of their aircraft, not the middle of their groups, which kilometres apart was empty sky)
	AirShow::Vec Crowd;
	// (and framed by the kind of aircraft in it, at the player's own zoom (Distance over its first 800 m): its middle
	// aircraft about 70 pixels across at 1920 for heavies, 45 for the rest, through the 55 degree lens; the look on its
	// aircraft, not on empty sky between them: on the middle of those within 350 m of the crowd's middle, else on the
	// one nearest it. The art director on a1acb552's frames, 22 November 08:13Z: Bremen's B-17s 145 to 290 pixels,
	// Pearl 01's and Midway 04's 10 to 25 pixel specks off the middle of the picture)
	double CrowdSpan = 0.0;
	// (flying smooth: its rings soft, the look going with the aircraft it is on, the framing by their mean span, all of
	// it AirDesk::Overview's, which Tools/air_show/air_smooth_probe --shake plays as here; the hard rings jumped the
	// whole picture each time an aircraft crossed one, Brian's "the bomber is shaking", 25 November 13:27Z; only with
	// the raid camera row on, S.bSteadyEye: off, the hard rings below as they were, to the byte)
	double OverAway = -1.0;
	if (S.Show.Smooth() && S.bSteadyEye)
	{
		// (release 2, row flyHoldFight: one formation or one fight held, as near as it fits, AirHold; off, or with several
		// squadrons in hand, the crowd of the groups picked above)
		const bool bWasSet = bLookSet;
		FVector HeldAt;
		if (HoldAim(Real, HeldAt, CrowdSpan, OverAway))
		{
			Focus = AirShow::Vec(HeldAt.X, HeldAt.Y, HeldAt.Z);
			if (bWasSet && !bLookSet)
			{
				AirParts::TellCut(GetWorld());
			}
		}
		else
		{
			const AirDesk::Overview::Aim OverAim = S.Over.Step(S.Show.Planes(), Picked, Real, FocusAnchor, !bLookSet);
			if (OverAim.bFound)
			{
				Focus = OverAim.Focus;
				CrowdSpan = OverAim.Span;
			}
			else if (Count > 0)
			{
				Focus = Sum * (1.0 / Count);
			}
			OverAway = OverAim.TypeAway;
		}
	}
	else if (AirDesk::CrowdOf(S.Show.Planes(), Picked, 1200.0, FocusAnchor, Crowd))
	{
		Focus = Crowd;
		std::vector<double> Spans;
		const AirShow::PlaneOut* Nearest = nullptr;
		double NearestFar2 = 1e18;
		AirShow::Vec Tight;
		int TightCount = 0;
		for (const AirShow::PlaneOut& P : S.Show.Planes())
		{
			if (!P.bShown || P.bFalling || P.bOnGround || std::find(Picked.begin(), Picked.end(), P.Group) == Picked.end())
			{
				continue;
			}
			const AirShow::Vec Off = P.At - Crowd;
			const double Far2 = Off.Dot(Off);
			if (Far2 > 1200.0 * 1200.0)
			{
				continue;
			}
			Spans.push_back(P.Span > 1.0 ? P.Span : 12.0);
			if (Far2 < NearestFar2)
			{
				NearestFar2 = Far2;
				Nearest = &P;
			}
			if (Far2 < 350.0 * 350.0)
			{
				Tight = Tight + P.At;
				++TightCount;
			}
		}
		if (!Spans.empty())
		{
			std::nth_element(Spans.begin(), Spans.begin() + Spans.size() / 2, Spans.end());
			CrowdSpan = Spans[Spans.size() / 2];
		}
		if (TightCount >= 2)
		{
			Focus = Tight * (1.0 / TightCount);
		}
		else if (Nearest)
		{
			Focus = Nearest->At;
		}
	}
	else if (Count > 0)
	{
		Focus = Sum * (1.0 / Count);
	}
	FVector Wanted = World(Focus.X, Focus.Y, Focus.Z);
	const double TypeAway = OverAway > 0.0 ? OverAway : CrowdSpan > 0.0 ? FMath::Clamp(CrowdSpan * 1920.0 / ((CrowdSpan >= 25.0 ? 70.0 : 45.0) * 2.0 * FMath::Tan(FMath::DegreesToRadians(27.5))), 250.0, 1500.0) : 800.0;
	// (the raid camera's row on, and flying smooth: the player's zoom eased on to where his scroll asked, AAirBattle::Zoom;
	// at rest once there)
	if (S.Show.Smooth() && S.bSteadyEye && S.ZoomWant > 0.0)
	{
		if (AirDesk::Overview::ZoomEase(Distance, S.ZoomVel, S.ZoomWant, Real))
		{
			S.ZoomWant = -1.0;
		}
	}
	double Away = Distance * TypeAway / 800.0, Down = Pitch, Heading = Yaw;
	// (release 2, row flyFightView: a fighter held, seen from the side with the most of the battle behind her; off, nothing)
	if (ShipsLook < 0 && GunsLook < 0 && !bChutesLook)
	{
		FightViewLook(Real, Focus, Away, Heading, Down);
	}
	StrategyAway = Away;
	StrategySpan = CrowdSpan;
	StrategyGroups = static_cast<int32>(Picked.size());
	// "The ships" picture: the overview cut to the ship that went down, from 1.6 km off and above, her neighbours and
	// the water round her in the frame (the art director's note: the first run framed the hills, no ship in sight).
	FVector ShipWorld;
	const bool bOnShip = ShipsLook >= 0 && Stage && Stage->IsRaised() && Stage->ShipAt(ShipsLook, ShipWorld);
	if (bOnShip)
	{
		Wanted = ShipWorld;
		Away = 1600.0;
		Down = -24.0;
		// At sea (the art director on build 1734, Midway 06: the carrier a small soft shape in a teal field): she fills
		// about a third of the picture's width, through a longer lens (35 degrees) from low enough that her smoke stands
		// up above her; the look a little over her waterline, so that she sits under the middle with her column over her.
		// She is seen from upwind (the art director on build 1760: from downwind her column leaned at the eye, its
		// nearest puffs huge and soft): the look 55 degrees off the wind's way, so her smoke streams away and across the
		// picture, of the two such eyes the one nearer her beam (she shows more of her length), and on a near tie her
		// sunlit side. In harbour the wide picture stands (Pearl Harbor 06: its columns across the harbour are what it is
		// for), its eye upwind and clear of them (below).
		double Long = 0.0;
		FVector Bow;
		bool bHarbour = true;
		if (Stage->ShipLie(ShipsLook, Long, Bow, bHarbour) && !bHarbour)
		{
			const double LensDegrees = 35.0;
			const FVector Abeam = FVector::CrossProduct(FVector::UpVector, Bow).GetSafeNormal();
			FVector Sun = Stage->TowardSun();
			Sun.Z = 0.0;
			Sun = Sun.GetSafeNormal();
			FVector Downwind = WorldVector(AirSky::Wind.X, AirSky::Wind.Y, 0.0).GetSafeNormal();
			if (Downwind.IsNearlyZero())
			{
				Downwind = -Abeam;
			}
			FVector Out = Abeam;
			double Best = -1e9;
			for (const double Turn : { 55.0, -55.0 })
			{
				// (the eye's way from her: upwind, turned Turn degrees, so the look runs that far off the wind's way)
				const FVector Way = (-Downwind).RotateAngleAxis(Turn, FVector::UpVector);
				const double Score = FMath::Abs(FVector::DotProduct(Way, Abeam)) + 0.25 * FMath::Max(0.0, FVector::DotProduct(Way, Sun));
				if (Score > Best)
				{
					Best = Score;
					Out = Way;
				}
			}
			// (seen at an angle off her length she shows that much of it, never less than a third; the frame is
			// 2 tan(lens/2) of the way wide)
			const double Shown = FMath::Max(FVector::CrossProduct(Out, Bow.GetSafeNormal()).Size(), 0.33) * Long;
			Away = FMath::Clamp(3.0 * Shown / (2.0 * FMath::Tan(FMath::DegreesToRadians(LensDegrees * 0.5))), 450.0, 1600.0);
			// (9 degrees down: the frame's top edge a little over the horizon, so her column stands against the sky and
			// not the sea; at 13 the top lay 2 to 3 degrees under it. The pre-check and the art director, 18:47Z)
			Down = -9.0;
			Heading = (-Out).Rotation().Yaw;
			Wanted = ShipWorld + FVector::UpVector * (0.12 * Long * U);
			Lens->SetFieldOfView(static_cast<float>(LensDegrees));
		}
		else if (Long > 0.0)
		{
			// In harbour (the art director on builds 1766 and 1770, Pearl Harbor 06: the eye stood inside a ship's
			// smoke column, the frame brown-black murk with almost no ship). The eye stands upwind of the row, 55 degrees
			// off the wind, so the columns lean away from it; at least 300 m clear of every column that stands or may
			// stand over the ships struck, sunk or moored beside her, from the picture's start to its end (chosen once,
			// held); and where the columns' spread leaves no such eye at 1.6 km, back and up until there is one. The
			// smoke is never thinned for it: the oil columns stay out of the near eye's fade (the effects rule).
			if (ShipsEyeFor != ShipsLook)
			{
				ShipsEyeFor = ShipsLook;
				const FVector Abeam = FVector::CrossProduct(FVector::UpVector, Bow).GetSafeNormal();
				FVector Sun = Stage->TowardSun();
				Sun.Z = 0.0;
				Sun = Sun.GetSafeNormal();
				FVector Downwind = WorldVector(AirSky::Wind.X, AirSky::Wind.Y, 0.0).GetSafeNormal();
				if (Downwind.IsNearlyZero())
				{
					Downwind = -Abeam;
				}
				TArray<FVector> Feet;
				Stage->SmokeFeet(ShipsLook, 800.0, Feet);
				// (a column: from its foot up 1.2 km, leaning downwind as it rises; its width grows with its height)
				auto Clear = [&Feet, &Downwind, U](const FVector& Eye_) -> double
				{
					double Least = 1e12;
					for (const FVector& Foot : Feet)
					{
						const FVector Top = Foot + (FVector::UpVector + Downwind * 0.8) * (1200.0 * U);
						const FVector Nearest = FMath::ClosestPointOnSegment(Eye_, Foot, Top);
						const double Up = (Nearest.Z - Foot.Z) / U;
						Least = FMath::Min(Least, FVector::Dist(Eye_, Nearest) / U - 0.12 * Up);
					}
					return Least;
				};
				// (the ways the eye may stand, upwind of the row and off the wind, best first: the one that shows her
				// broadside and is lit from behind the eye, then the others, nearer the wind and farther off it)
				TArray<TPair<double, FVector>> Ways;
				for (const double Turn : { 55.0, -55.0, 35.0, -35.0, 75.0, -75.0 })
				{
					const FVector Way = (-Downwind).RotateAngleAxis(Turn, FVector::UpVector);
					const double Score = FMath::Abs(FVector::DotProduct(Way, Abeam)) + 0.25 * FMath::Max(0.0, FVector::DotProduct(Way, Sun)) - 0.004 * (FMath::Abs(Turn) - 55.0) * (FMath::Abs(Turn) - 55.0) / 20.0;
					Ways.Add(TPair<double, FVector>(Score, Way));
				}
				Ways.Sort([](const TPair<double, FVector>& A, const TPair<double, FVector>& B) { return A.Key > B.Key; });
				// (clear of every column by 700 m, or by 0.35 of the eye's way to her, whichever is more: at 300 m on build
				// 1778 a near column out of focus still filled 45 per cent of the picture, the art director 17:54Z: 60 per
				// cent of it clear, no column inside the near eye's fade. The nearest eye that is, any of the ways)
				ShipsEyeHeading = (-Ways[0].Value).Rotation().Yaw;
				ShipsEyeAway = 1600.0;
				ShipsEyeDown = -24.0;
				bool bFound = false;
				for (int32 Step = 0; Step <= 16 && !bFound; ++Step)
				{
					const double Away_ = 1600.0 + Step * 250.0, Down_ = -24.0 - Step * 1.25;
					for (const TPair<double, FVector>& Way : Ways)
					{
						const double Heading_ = (-Way.Value).Rotation().Yaw;
						const FVector Eye_ = ShipWorld - FRotator(Down_, Heading_, 0.0).Vector() * Away_ * U;
						if (Clear(Eye_) >= FMath::Max(700.0, 0.35 * Away_))
						{
							ShipsEyeHeading = Heading_;
							ShipsEyeAway = Away_;
							ShipsEyeDown = Down_;
							bFound = true;
							break;
						}
					}
				}
				if (!bFound)
				{
					// (none clear: the farthest and steepest of the best way)
					ShipsEyeAway = 1600.0 + 16 * 250.0;
					ShipsEyeDown = -24.0 - 16 * 1.25;
				}
				UE_LOG(LogTheater, Display, TEXT("Air battle: the ships picture in harbour, %d columns %s: %.0f m off, %.1f degrees down, heading %.0f"), Feet.Num(),
					bFound ? TEXT("kept clear") : TEXT("not all kept clear"), ShipsEyeAway, -ShipsEyeDown, ShipsEyeHeading);
			}
			Away = ShipsEyeAway;
			Down = ShipsEyeDown;
			Heading = ShipsEyeHeading;
		}
	}
	// "The guns fire back" picture (item 14; the Mac builder on r2d: no picture showed a ship's guns at work, the ships
	// picture coming after the raid or on a carrier already ablaze): the ship of the first attack run on a ship, seen
	// side-on to the line from her to the aircraft her guns are on, so that her tracers and the heavy bursts climb across
	// the picture toward him. The look is at two fifths of the way from her to him, 4 degrees down: she sits low in the
	// frame with the sea round her, he high against the sky, the horizon between. Its way is chosen once (of the two
	// side-on ways the one upwind, so her smoke leans away, and with the sun behind the eye) and held to its end.
	FVector GunShip;
	const bool bOnGuns = !bOnShip && GunsLook >= 0 && Stage && Stage->IsRaised() && Stage->ShipAt(GunsLook, GunShip);
	if (bOnGuns)
	{
		for (const AirShow::PlaneOut& P : S.Show.Planes())
		{
			if (P.Key == GunsOn && P.bShown)
			{
				GunsPlane = World(P.At.X, P.At.Y, P.At.Z);
				break;
			}
		}
		const FVector Line = GunsPlane - GunShip;
		const FVector Across(Line.X, Line.Y, 0.0);
		if (GunsEyeFor != GunsLook)
		{
			GunsEyeFor = GunsLook;
			FVector Along = Across.GetSafeNormal();
			if (Along.IsNearlyZero())
			{
				// (he is straight over her: side-on to her length)
				double Long = 0.0;
				FVector Bow;
				bool bHarbour = true;
				Along = Stage->ShipLie(GunsLook, Long, Bow, bHarbour) ? Bow.GetSafeNormal() : FRotator(0.0, Yaw, 0.0).Vector();
			}
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Along).GetSafeNormal();
			FVector Sun = Stage->TowardSun();
			Sun.Z = 0.0;
			Sun = Sun.GetSafeNormal();
			const FVector Upwind = -WorldVector(AirSky::Wind.X, AirSky::Wind.Y, 0.0).GetSafeNormal();
			const FVector Way = FVector::DotProduct(Side, Upwind) + FVector::DotProduct(Side, Sun) >= 0.0 ? Side : -Side;
			GunsEyeHeading = (-Way).Rotation().Yaw;
			UE_LOG(LogTheater, Display, TEXT("Air battle: the guns fire back picture, heading %.0f, the aircraft %.0f m along and %.0f m up from her"), GunsEyeHeading, Across.Size() / U, Line.Z / U);
		}
		// (both in the frame with an eighth to spare: at 55 degrees it is 2 tan 27.5 of the way wide, and at 16:9
		// 2 tan 16.3 of it high; never nearer than 350 m, never farther than 2.6 km. With a quarter to spare, and 450 m
		// at least, both were small: "frame both tighter", the art director on 2b177386's 06b, 22 November 04:16Z)
		const double Wide = Across.Size() / U, High = FMath::Abs(Line.Z) / U;
		Away = FMath::Clamp(FMath::Max(0.68 * Wide / FMath::Tan(FMath::DegreesToRadians(27.5)), 0.68 * High / FMath::Tan(FMath::DegreesToRadians(16.3))), 350.0, 2600.0);
		Wanted = GunShip + Line * 0.4;
		Down = -4.0;
		Heading = GunsEyeHeading;
	}
	// The parachutes picture (the art director on a1acb552's frames, item 8): the open canopies that hang together,
	// followed down, from 300 m off and a little under them, so they stand against the sky with the sea or the cloud
	// under them; the middle of those within 1.5 km of where they were last.
	const bool bOnChutes = bChutesLook && !bOnShip && !bOnGuns;
	if (bOnChutes)
	{
		FVector ChuteSum = FVector::ZeroVector;
		int32 ChuteCount = 0;
		for (const AirShow::Thing& T : S.Show.Things())
		{
			const FVector ChuteAt = World(T.At.X, T.At.Y, T.At.Z);
			if (T.Kind == AirShow::ThingKind::Chute && T.bOpen && T.Man.Down < 0.0 && FVector::Dist(ChuteAt, ChutesWorld) < 1500.0 * U)
			{
				ChuteSum += ChuteAt;
				++ChuteCount;
			}
		}
		if (ChuteCount > 0)
		{
			ChutesWorld = ChuteSum / ChuteCount;
		}
		Wanted = ChutesWorld;
		Away = 300.0;
		Down = 4.0;
	}
	// (the look carried with the crowd as it moves, and only a jump to another crowd eased: eased all the way, at the
	// clock's x10 the look trailed the raid by a kilometre and more, and the strategy pictures before the meeting showed
	// empty sky, the art director on 2b177386's Pearl 01, Midway 01 and Bremen 01, 22 November 04:16Z)
	if (bLookSet && !bOnShip && !bOnGuns && !bOnChutes && S.Show.Smooth() && S.bSteadyEye)
	{
		// (flying smooth: carried with the aircraft it is on and eased on to the rest, AirDesk::Overview::Look; in the
		// show's metres, Wanted being World(Focus) here)
		// (row flyFightView: less what it was moved by for the fighter held, and moved for her anew; off, as it was)
		const AirShow::Vec LookWas = AirShow::Vec(LookAt.Y / U, LookAt.X / U, LookAt.Z / U) - S.View.Kept();
		const AirShow::Vec LookNow = FightViewKeep(Real, S.Over.Look(LookWas, Focus, Real), Away, Heading, Down);
		LookAt = World(LookNow.X, LookNow.Y, LookNow.Z);
	}
	else if (bLookSet && !bOnShip && !bOnGuns && !bOnChutes)
	{
		const FVector Moved = Wanted - LookWanted;
		if (Moved.Size() < 150.0 * U)
		{
			LookAt += Moved;
		}
		LookAt = FMath::Lerp(LookAt, Wanted, AirParts::Smooth(Real, 1.2));
	}
	else
	{
		LookAt = Wanted;
		S.View.KeepNone(); // (a ship's, the guns' or the parachutes' picture, or a cut)
		if (S.bFightView && !bOnShip && !bOnGuns && !bOnChutes && S.Show.Smooth() && S.bSteadyEye)
		{
			const AirShow::Vec LookNow = FightViewKeep(Real, Focus, Away, Heading, Down);
			LookAt = World(LookNow.X, LookNow.Y, LookNow.Z);
		}
	}
	LookWanted = Wanted;
	bLookSet = true;
	const FRotator Facing(Down, Heading, 0.0);
	auto EyeFrom = [this, &Facing, U](const FVector& Look_, double Away_)
	{
		FVector From_ = Look_ - Facing.Vector() * Away_ * U;
		if (Stage && Stage->IsRaised())
		{
			From_.Z = FMath::Max(From_.Z, Stage->GroundZ(From_) + 40.0 * U);
		}
		From_.Z = FMath::Max(From_.Z, 40.0 * U);
		return From_;
	};
	FVector From = EyeFrom(LookAt, Away);
	// (the camera rules' 13: an eye within twice a fuel ball's width in its first 2 s is cut on its flash, here drawn
	// back along its own line until it is clear, the look kept. In the strategy view the player's zoom is drawn back
	// with it, so the eye stays there after the ball; the pictures' own framings come back when the ball is out)
	if (BallsNear.Num() > 0 && !(S.bFlying && S.GlideT >= 0.0) && IntoFuelBall(From) > 0.0)
	{
		const double Was = Away;
		for (int32 Step = 0; Step < 16 && IntoFuelBall(From) > 0.0; ++Step)
		{
			Away *= 1.25;
			From = EyeFrom(LookAt, Away);
		}
		if (!bOnShip && !bOnGuns && !bOnChutes)
		{
			Distance = FMath::Clamp(Distance * Away / FMath::Max(Was, 1.0), 120.0, 20000.0);
			// (the raid camera's row on: a zoom on its way is given up, the eye stays drawn back)
			if (S.Show.Smooth() && S.bSteadyEye)
			{
				S.ZoomWant = -1.0;
				S.ZoomVel = 0.0;
			}
		}
		AirParts::TellCut(GetWorld());
		++BallCuts;
		UE_LOG(LogTheater, Display, TEXT("Air battle: the overview drawn back off a fuel ball's flash, %.0f m off to %.0f (rule 13, cut %d)."), Was, Away, BallCuts);
	}
	Eye->SetActorLocationAndRotation(From, (LookAt - From).Rotation());
	// (the raid camera's row on: the strategy camera's jumps for the log's 5 s sky line, SteadyEyeSky: a frame whose eye
	// or look moves more than 20 px on a 1920 picture through the 55 degree lens at its distance, beyond its last frame's
	// own motion; a cut (a ride, a fuel ball's), a picture's own framing or the glide starts it afresh)
	if (S.Show.Smooth() && S.bSteadyEye)
	{
		const bool bCount = !(S.bFlying && S.GlideT >= 0.0) && !bOnShip && !bOnGuns && !bOnChutes && Real > 0.0 && Away > 1.0;
		if (!bCount || S.JumpFrame + 1 != GFrameCounter || S.JumpBallCuts != BallCuts)
		{
			S.JumpRun = 0;
		}
		if (bCount)
		{
			if (S.JumpRun >= 2 && S.JumpDt > 0.0)
			{
				const double K = Real / S.JumpDt;
				const double Wide = 2.0 * Away * U * FMath::Tan(FMath::DegreesToRadians(27.5));
				const double EyeHop = (From - S.JumpEye[0] - (S.JumpEye[0] - S.JumpEye[1]) * K).Size();
				const double LookHop = (LookAt - S.JumpLook[0] - (S.JumpLook[0] - S.JumpLook[1]) * K).Size();
				if (FMath::Max(EyeHop, LookHop) * 1920.0 / Wide > 20.0)
				{
					++S.OverJumps;
				}
			}
			S.JumpEye[1] = S.JumpEye[0];
			S.JumpEye[0] = From;
			S.JumpLook[1] = S.JumpLook[0];
			S.JumpLook[0] = LookAt;
			S.JumpDt = Real;
			S.JumpRun = FMath::Min(S.JumpRun + 1, 2);
		}
		S.JumpFrame = GFrameCounter;
		S.JumpBallCuts = BallCuts;
	}
	if (S.bFlying && S.GlideT >= 0.0)
	{
		// The glide from the flyover's last eye into the strategy view, eased in and out; the film's frame draws back.
		S.GlideT += Real;
		const double Into = FMath::Clamp(S.GlideT / FMath::Max(S.GlideLong, 0.1), 0.0, 1.0);
		const double Eased = Into * Into * (3.0 - 2.0 * Into);
		S.FlyBars = 1.0 - Eased;
		if (Into >= 1.0)
		{
			S.bFlying = false;
			S.FlyBars = 0.0;
			S.FlyEndRealT = RealT;
		}
		else
		{
			const FQuat Toward = FQuat::Slerp(S.GlideFacing.Quaternion(), (LookAt - From).Rotation().Quaternion(), Eased);
			Eye->SetActorLocationAndRotation(FMath::Lerp(S.GlideEye, From, Eased), Toward.Rotator());
			Lens->SetFieldOfView(static_cast<float>(FMath::Lerp(AirDesk::Flyover::Lens, 55.0, Eased)));
		}
	}
	// (the row "flyLockOn": let go of an aircraft, the eye glides from where it was into this view: LockGlide; off, never)
	if (S.LockGlideT >= 0.0)
	{
		LockGlide(Real, From, LookAt);
	}
}

void AAirBattle::TimeEyeAim(double Real)
{
	// The timing eye ("-TheaterAirTimeEye=box", "=far" or "=both": development only, for the Mac's timing run of the
	// finer B-17, AIR-SCENE.md; no row, no option, nothing changes without the word). Set after AimEye each frame, so
	// that the flyover, the picture run's rides and a click move the eye for nothing. "both": box for its first two
	// minutes, then far until the battle is over, so that one launch times both.
	const int32 Asked = TimeEyeAsked();
	if (Asked == 0 || !Eye || !bBegun || !State.IsValid())
	{
		return;
	}
	FAirBattleState& S = *State;
	if (S.bWarming)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (TimeEyeFrom < 0.0)
	{
		TimeEyeFrom = Now;
		TimeEyeLogAt = Now + 5.0;
		// (its frames a second are the speed log's: on for the run, so that there is one meter)
		if (IConsoleVariable* SpeedLog = IConsoleManager::Get().FindConsoleVariable(TEXT("tc.Speed.Log")))
		{
			SpeedLog->Set(1, ECVF_SetByCode);
		}
		UE_LOG(LogTheater, Display, TEXT("Air battle: time eye %s: held from 2 s on, until the battle is over; a line every 5 s."), Asked == 1 ? TEXT("box") : Asked == 2 ? TEXT("far") : TEXT("both (box to 2 min, then far)"));
	}
	// (the battle over: the run quits, as the picture run does)
	if (S.bOver && !bTimeEyeQuit)
	{
		bTimeEyeQuit = true;
		UE_LOG(LogTheater, Display, TEXT("Air battle: time eye: the battle is over; the run quits in 3 s."));
		QuitAt = RealT + 3.0;
	}
	if (Now - TimeEyeFrom < 2.0)
	{
		return;
	}
	// (this frame's eye: "both" box until two minutes in, then far; its rider let go as it turns far)
	const int32 Mode = Asked == 3 ? (Now - TimeEyeFrom < 122.0 ? 1 : 2) : Asked;
	if (Mode == 2 && TimeEyeKey >= 0)
	{
		TimeEyeKey = -1;
		TimeEyeAhead = FVector::ZeroVector;
		AirParts::TellCut(GetWorld());
	}
	const double U = UnitsPerMetre;
	const std::vector<AirShow::PlaneOut>& Out = S.Show.Planes();
	// The largest bomber group still up (its bombers shown, not falling, not on the ground): kept while any of it is.
	TMap<int32, int32> Up;
	for (const AirShow::PlaneOut& P : Out)
	{
		if (!P.bFighter && P.bShown && !P.bFalling && !P.bOnGround)
		{
			Up.FindOrAdd(P.Group) += 1;
		}
	}
	if (!Up.Contains(TimeEyeGroup))
	{
		TimeEyeGroup = -1;
		TimeEyeKey = -1;
		int32 Most = 0;
		for (const TPair<int32, int32>& Each : Up)
		{
			if (Each.Value > Most)
			{
				Most = Each.Value;
				TimeEyeGroup = Each.Key;
			}
		}
	}
	if (TimeEyeGroup < 0)
	{
		return; // (no bomber up: the eye is left where the battle put it)
	}
	// Its middle, and the way it flies (its bombers' noses, level, summed).
	FVector Middle = FVector::ZeroVector;
	FVector Ahead = FVector::ZeroVector;
	int32 Count = 0;
	for (const AirShow::PlaneOut& P : Out)
	{
		if (P.Group == TimeEyeGroup && !P.bFighter && P.bShown && !P.bFalling && !P.bOnGround)
		{
			Middle += World(P.At.X, P.At.Y, P.At.Z);
			Ahead += FRotator(P.Pitch, P.Heading, P.Bank).Quaternion().GetForwardVector();
			++Count;
		}
	}
	if (Count == 0)
	{
		return;
	}
	Middle /= static_cast<double>(Count);
	// "box": a bomber nearest the middle, kept until she falls or is lost; her own way ahead.
	const AirShow::PlaneOut* Rider = nullptr;
	if (Mode == 1)
	{
		double Nearest = TNumericLimits<double>::Max();
		const AirShow::PlaneOut* Best = nullptr;
		for (const AirShow::PlaneOut& P : Out)
		{
			if (P.Group != TimeEyeGroup || P.bFighter || !P.bShown || P.bFalling || P.bOnGround)
			{
				continue;
			}
			if (P.Key == TimeEyeKey)
			{
				Rider = &P;
			}
			const double Off = FVector::DistSquared(World(P.At.X, P.At.Y, P.At.Z), Middle);
			if (Off < Nearest)
			{
				Nearest = Off;
				Best = &P;
			}
		}
		const bool bCut = Rider == nullptr;
		if (bCut)
		{
			Rider = Best;
		}
		if (!Rider)
		{
			return;
		}
		TimeEyeKey = Rider->Key;
		Ahead = FRotator(Rider->Pitch, Rider->Heading, Rider->Bank).Quaternion().GetForwardVector();
		if (bCut)
		{
			TimeEyeAhead = FVector::ZeroVector;
			AirParts::TellCut(GetWorld()); // (a cut to a new rider, as the close view's: AimEye)
		}
	}
	TimeEyeAhead = TimeEyeAhead.IsNearlyZero() ? Ahead.GetSafeNormal() : (TimeEyeAhead + (Ahead.GetSafeNormal() - TimeEyeAhead) * AirParts::Smooth(Real, 0.33)).GetSafeNormal();
	FVector Flat(TimeEyeAhead.X, TimeEyeAhead.Y, 0.0);
	Flat = Flat.IsNearlyZero() ? FVector::ForwardVector : Flat.GetSafeNormal();
	const FVector FlatRight = FVector::CrossProduct(FVector::UpVector, Flat).GetSafeNormal();
	FVector Want, Look;
	UCameraComponent* Lens = Eye->GetCameraComponent();
	if (Mode == 1)
	{
		// (as the close view rides a bomber, AimEye: behind her tail and above it, a little out on her right, looking a
		// little past her nose)
		const FVector Body = World(Rider->At.X, Rider->At.Y, Rider->At.Z);
		const double Size = FMath::Max(12.0, Rider->Span);
		Want = Body - TimeEyeAhead * Size * 1.8 * U + FlatRight * Size * 0.55 * U + FVector::UpVector * Size * 0.45 * U;
		Look = Body + TimeEyeAhead * Size * 1.2 * U;
		Lens->SetFieldOfView(62.0f);
	}
	else
	{
		// (a kilometre off the group's middle on its right, level with it, looking at it)
		Want = Middle + FlatRight * 1000.0 * U;
		Look = Middle;
		Lens->SetFieldOfView(55.0f);
	}
	Lens->PostProcessSettings.MotionBlurAmount = 0.0f;
	Eye->SetActorLocationAndRotation(Want, (Look - Want).Rotation());
	// One line every five seconds: the speed log's frames, and what the scene drew.
	if (Now >= TimeEyeLogAt)
	{
		TimeEyeLogAt = Now + 5.0;
		int32 NearDrawn = 0, NearMade = 0, FineMade = 0, OwnMeshes = 0;
		for (const TPair<int32, FPlaneMade>& Each : PlaneMade)
		{
			const TObjectPtr<UProceduralMeshComponent>* Have = Planes.Find(Each.Key);
			const bool bOwn = Have && *Have && (*Have)->IsVisible();
			OwnMeshes += bOwn ? 1 : 0;
			NearDrawn += bOwn && Each.Value.bNear ? 1 : 0;
			NearMade += Each.Value.bNearMade ? 1 : 0;
			FineMade += Each.Value.bFine && Each.Value.bNearMade ? 1 : 0;
		}
		double Seconds = 0.0, Rate = 0.0, WorstMs = 0.0;
		const FString Frames = TheaterSpeed::LastWindow(Seconds, Rate, WorstMs)
			? FString::Printf(TEXT("%.1f frames a second, worst frame %.1f ms (the speed log's last %.1f s)"), Rate, WorstMs, Seconds)
			: FString(TEXT("no frames yet from the speed log"));
		UE_LOG(LogTheater, Display, TEXT("Air battle: time eye %s: %s; near shapes drawn %d of %d on their own meshes; close-up copies made %d, of them the finer B-17's %d (the most %d, -TheaterAirB17FineNear=N); far and light copies %d; group %d, %d bombers up."),
			Mode == 1 ? TEXT("box") : TEXT("far"), *Frames, NearDrawn, OwnMeshes, NearMade, FineMade, B17FineNearMost(), CopiesDrawn, TimeEyeGroup, Count);
	}
}

void AAirBattle::Orbit(const FVector2D& DeltaPixels)
{
	// (the row "flyLockOn": flying with an aircraft, the drag turns the eye round it, Battle/FreeEye; off, never)
	if (State.IsValid() && State->LockKey >= 0)
	{
		State->LockTurn += DeltaPixels.X * 0.25;
		State->LockTilt += DeltaPixels.Y * 0.2;
		return;
	}
	// (the row "flyFightView": what the camera had laid over his own way of looking is his from here; off, nothing)
	if (State.IsValid())
	{
		FightViewTaken();
	}
	Yaw += DeltaPixels.X * 0.25;
	Pitch = FMath::Clamp(Pitch - DeltaPixels.Y * 0.2, -80.0, 10.0);
}

UTexture2D* AAirBattle::FlagPicture(const FString& Tag)
{
	ACampaignMapActor* Map = Table.Get();
	if (!Map && GetWorld())
	{
		TActorIterator<ACampaignMapActor> It(GetWorld());
		Map = It ? *It : nullptr;
	}
	return Map && !Tag.IsEmpty() ? Map->GetFlagTexture(Tag) : nullptr;
}

void AAirBattle::Zoom(float Steps)
{
	// (the row "flyLockOn": flying with an aircraft, the wheel draws the eye in and out along its boom; off, never)
	if (State.IsValid() && State->LockKey >= 0)
	{
		State->LockZoom += Steps;
		return;
	}
	// (the raid camera's row on, and flying smooth: the scroll sets where the zoom is going, from where it was already
	// going, and AimEye eases it there, AirDesk::Overview::ZoomEase; a notch landed whole in one frame, the picture
	// stepping 15% at each. Off, as it was)
	if (State.IsValid() && State->Show.Smooth() && State->bSteadyEye)
	{
		const double From = State->ZoomWant > 0.0 ? State->ZoomWant : Distance;
		State->ZoomWant = FMath::Clamp(From * FMath::Pow(0.85, static_cast<double>(Steps)), 120.0, 20000.0);
		return;
	}
	Distance = FMath::Clamp(Distance * FMath::Pow(0.85, static_cast<double>(Steps)), 120.0, 20000.0);
}

void AAirBattle::PlaceTags()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_PlaceTags);
	THEATER_SPEED_SCOPE(AirTags);
	FAirBattleState& S = *State;
	S.TagAt.clear();
	APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Controller)
	{
		return;
	}
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D Size;
		GEngine->GameViewport->GetViewportSize(Size);
		S.ViewportPixels = Size;
	}
	// Each tag's place over its formation. Groups never stack (b384(d)): the screen, which knows how wide each tag is
	// drawn, gathers tags that would touch into one block (SAirBattleScreen::OnPaint).
	for (const AirDesk::Tag& T : S.Words.Tags)
	{
		AirShow::Vec Middle;
		double Face = 0.0;
		if (T.bGone || !S.Show.Middle(T.Id, Middle, Face))
		{
			continue;
		}
		FVector2D OnScreen;
		if (Controller->ProjectWorldLocationToScreen(World(Middle.X, Middle.Y, Middle.Z + 80.0), OnScreen, false)
			&& OnScreen.X >= 0.0 && OnScreen.Y >= 0.0 && OnScreen.X <= S.ViewportPixels.X && OnScreen.Y <= S.ViewportPixels.Y)
		{
			S.TagAt[T.Id] = OnScreen;
		}
	}
	// The ridden aircraft's box on the screen (the Mac's release 2 check: the dispatches covered it in Bremen, Midway
	// and Oahu 03 and 05, and a group's tag sat on it in Oahu 05): the corners of its wings, nose, tail and fin, as
	// it flies.
	S.bRiddenOn = false;
	if (S.bClose)
	{
		for (const AirShow::PlaneOut& P : S.Show.Planes())
		{
			if (P.Key != S.Subject.Plane || !P.bShown)
			{
				continue;
			}
			const FQuat Attitude = FRotator(P.Pitch, P.Heading, P.Bank).Quaternion();
			const FVector Body = World(P.At.X, P.At.Y, P.At.Z);
			const double Half = 0.5 * FMath::Max(P.Span, 8.0) * UnitsPerMetre;
			const FVector Ways[3] = { Attitude.GetForwardVector() * Half * 0.85, Attitude.GetRightVector() * Half, Attitude.GetUpVector() * Half * 0.3 };
			FVector2D Min(1e9, 1e9), Max(-1e9, -1e9);
			int32 Seen = 0;
			for (int32 Corner = 0; Corner < 8; ++Corner)
			{
				const FVector At = Body + Ways[0] * ((Corner & 1) ? 1.0 : -1.0) + Ways[1] * ((Corner & 2) ? 1.0 : -1.0) + Ways[2] * ((Corner & 4) ? 1.0 : -1.0);
				FVector2D OnScreen;
				if (Controller->ProjectWorldLocationToScreen(At, OnScreen, false))
				{
					Min = FVector2D(FMath::Min(Min.X, OnScreen.X), FMath::Min(Min.Y, OnScreen.Y));
					Max = FVector2D(FMath::Max(Max.X, OnScreen.X), FMath::Max(Max.Y, OnScreen.Y));
					++Seen;
				}
			}
			if (Seen == 8)
			{
				S.RiddenMin = FVector2D(FMath::Max(Min.X, 0.0), FMath::Max(Min.Y, 0.0));
				S.RiddenMax = FVector2D(FMath::Min(Max.X, S.ViewportPixels.X), FMath::Min(Max.Y, S.ViewportPixels.Y));
				S.bRiddenOn = S.RiddenMax.X > S.RiddenMin.X && S.RiddenMax.Y > S.RiddenMin.Y;
			}
			break;
		}
	}
	// (the row "flyLockOn": the label of the aircraft flown with, under it: AirBattleCamera.cpp, CameraTags; off, never)
	if (S.LockKey >= 0)
	{
		CameraTags();
	}
}

int32 AAirBattle::TagUnder(const FVector2D& Pixel) const
{
	const FAirBattleState& S = *State;
	// A tag as drawn (a block's last line is its first tag's); else the formation nearest the click.
	for (auto Box = S.TagBoxes.rbegin(); Box != S.TagBoxes.rend(); ++Box)
	{
		if (S.TagAt.count(Box->Id) && Pixel.X >= Box->Min.X && Pixel.X <= Box->Max.X && Pixel.Y >= Box->Min.Y && Pixel.Y <= Box->Max.Y)
		{
			return Box->Id;
		}
	}
	int32 Best = -1;
	double BestD = 60.0;
	for (const auto& Pair : S.TagAt)
	{
		const double D = FVector2D::Distance(Pair.second, Pixel);
		if (D < BestD)
		{
			BestD = D;
			Best = Pair.first;
		}
	}
	return Best;
}

bool AAirBattle::BoardUnder(const FVector2D& Pixel, double Height, FVector2D& OutBoard) const
{
	APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	FVector From, Way;
	if (!Controller || !Controller->DeprojectScreenPositionToWorld(static_cast<float>(Pixel.X), static_cast<float>(Pixel.Y), From, Way) || FMath::Abs(Way.Z) < 1e-4)
	{
		return false;
	}
	const double Along = (Height * UnitsPerMetre - From.Z) / Way.Z;
	if (Along <= 0.0)
	{
		return false;
	}
	const FVector Hit = From + Way * Along;
	OutBoard = FVector2D(Hit.Y / UnitsPerMetre, Hit.X / UnitsPerMetre);
	return true;
}

void AAirBattle::PickAt(const FVector2D& Pixel, bool bAdd)
{
	FAirBattleState& S = *State;
	// (the rows "flyLockOn" and "flyFollowKeep", Brian's items 25 and 13: a click on an aircraft flies with it, a click off
	// it lets go, and a squadron is taken only on its tag as drawn: AirBattleCamera.cpp, PickCamera. Off, as it was)
	if ((S.bLockOn || S.bFollowKeep) && PickCamera(Pixel, bAdd))
	{
		return;
	}
	const int32 Id = TagUnder(Pixel);
	const AirDesk::Tag* Tag = Id >= 0 ? S.TagOf(Id) : nullptr;
	if (!bAdd)
	{
		S.Hand.clear();
	}
	if (Tag && Tag->bMine && std::find(S.Hand.begin(), S.Hand.end(), Id) == S.Hand.end())
	{
		S.Hand.push_back(Id);
	}
	if (Tag && Tag->bMine)
	{
		TakeWithIt(Pixel, Id); // (release 2, the row flyWingCards: one name for a formation's squadrons)
	}
	// (in the close view a click on a tag rides that squadron, his or the enemy's: the chase view's switch)
	if (Tag && S.bClose && !S.bFlying && Id != S.RideGroup)
	{
		const int Key = AirDesk::RideStep(S.Show.Planes(), Id, -1, 0);
		if (Key >= 0)
		{
			RideOn(Id, Key);
		}
	}
}

void AAirBattle::RideAt(const FVector2D& Pixel)
{
	FAirBattleState& S = *State;
	if (S.bCard || S.bFlying)
	{
		return;
	}
	// (the rows "flyLockOn" and "flyFollowKeep": a double click rides the aircraft under it, or with the follow's row the
	// squadron whose tag is drawn there, never the nearest formation's: AirBattleCamera.cpp, RideCamera. Off, as it was)
	if ((S.bLockOn || S.bFollowKeep) && RideCamera(Pixel))
	{
		return;
	}
	const int32 Id = TagUnder(Pixel);
	if (Id < 0 || !S.TagOf(Id))
	{
		return;
	}
	const int Key = AirDesk::RideStep(S.Show.Planes(), Id, -1, 0);
	if (Key < 0)
	{
		S.Note = "That squadron has no aircraft in the air to ride.";
		S.NoteAge = 0.0;
		return;
	}
	RideOn(Id, Key);
}

void AAirBattle::RideOn(int32 Group, int32 Key)
{
	FAirBattleState& S = *State;
	// (the row "flyLockOn": a ride takes the eye off the aircraft flown with, a cut as every ride is; off, never locked)
	if (S.bLockOn)
	{
		LockDrop();
	}
	S.bClose = true;
	S.RideGroup = Group;
	S.Subject = AirDesk::Subject();
	S.Subject.Plane = Key;
	for (const AirShow::PlaneOut& P : S.Show.Planes())
	{
		if (P.Key == Key)
		{
			S.Subject.Other = P.Target;
		}
	}
	CloseEye = FVector::ZeroVector; // (a cut to the aircraft, never a swoop across the sky)
}

void AAirBattle::OrderAt(const FVector2D& Pixel)
{
	FAirBattleState& S = *State;
	if (S.Hand.empty())
	{
		return;
	}
	const int32 Id = TagUnder(Pixel);
	const AirDesk::Tag* Tag = Id >= 0 ? S.TagOf(Id) : nullptr;
	if (Tag && !Tag->bMine)
	{
		Order(AirParts::Wide(S.Desk.Attack(S.Hand, Id)));
		return;
	}
	AirShow::Vec Middle;
	double Face = 0.0;
	const double Height = S.Show.Middle(S.Hand.front(), Middle, Face) ? Middle.Z : 4500.0;
	FVector2D Board;
	if (BoardUnder(Pixel, Height, Board))
	{
		Order(AirParts::Wide(S.Desk.Move(S.Hand, Board.X, Board.Y)));
	}
}

bool AAirBattle::Order(const FString& Command, bool bQuiet)
{
	FAirBattleState& S = *State;
	if (Command.IsEmpty())
	{
		return false;
	}
	if (S.bReplay || !Session)
	{
		S.Note = "A recorded battle: it plays as it was fought.";
		S.NoteAge = 0.0;
		return false;
	}
	FString Reply, Error;
	if (!Session->CallBattle(TEXT("battleOrder"), TEXT("[") + Command + TEXT("]"), Reply, Error))
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: TC.battleOrder failed: %s"), *Error);
		return false;
	}
	const bool bTaken = Reply.Contains(TEXT("true"));
	if (bTaken)
	{
		S.Ledger.Took(AirParts::Narrow(Command), S.Desk.Head().Contact >= 0.0);
	}
	if (bQuiet)
	{
		return bTaken;
	}
	S.bOrderGiven = S.bOrderGiven || bTaken;
	if (!bTaken)
	{
		const std::string Spent = S.Desk.CanStrafe() ? std::string() : AirHand::SpentSays(S.Show.Groups(), S.Desk.MySideIndex(), S.Hand, false);
		S.Note = Spent.empty() ? std::string("That order cannot be given now.") : Spent;
		S.NoteAge = 0.0;
		return false;
	}
	CampaignSounds::Play(this, TEXT("stamp"));
	return true;
}

void AAirBattle::Press(const FString& Button)
{
	FAirBattleState& S = *State;
	if (Button == TEXT("skip"))
	{
		// (a click or a key during the flyover: its shots end and a short glide takes the eye to the battle)
		if (S.bFlying && S.GlideT < 0.0)
		{
			S.bFilmCut = true; // (the row "flyStraightIn", with the formations still apart: the blink takes him there)
			if (!FilmCuts())
			{
				S.GlideT = 0.0;
				S.GlideLong = 0.8;
				bLookSet = false;
			}
		}
		return;
	}
	// (the rows "flyLockOn" and "flyFollowKeep": Esc lets go of the aircraft flown with, or of the squadron followed:
	// AirBattleCamera.cpp, CameraPress; off, neither is ever pressed)
	if (Button == TEXT("unlock") || Button == TEXT("unwatch"))
	{
		CameraPress(Button);
		return;
	}
	if (S.bCard)
	{
		if (Button == TEXT("continue"))
		{
			Finish();
		}
		return;
	}
	if (Button == TEXT("ride"))
	{
		// (the rows "flyLockOn" and "flyFollowKeep": into the close view the lock is dropped, a cut; out of it the strategy
		// view follows the squadron ridden. Off, as it was)
		if (S.bLockOn)
		{
			LockDrop();
		}
		if (S.bFollowKeep && S.bClose && S.RiddenGroup() >= 0)
		{
			S.Watch = S.RiddenGroup();
		}
		S.bClose = !S.bClose;
		bRideOther = bRideOther && S.bClose; // (a ride taken off ends a ride of the other side's; the next is his own)
		S.Subject = AirDesk::Subject();
		S.RideGroup = -1;
		CloseEye = FVector::ZeroVector;
		return;
	}
	if (Button.StartsWith(TEXT("ride:")))
	{
		// The chase view's steps (Brian, 21 November 05:52Z: "you can then move from one plane to the next"): along the
		// squadron ridden, or to the next squadron's leader; the squadron stepped to is his choice from then on.
		if (!S.bClose || S.bFlying)
		{
			return;
		}
		const std::vector<AirShow::PlaneOut>& Out = S.Show.Planes();
		const int Squadron = S.RideGroup >= 0 ? S.RideGroup : S.RiddenGroup();
		const bool bAircraft = Button == TEXT("ride:next") || Button == TEXT("ride:prev");
		const int Way = Button == TEXT("ride:prev") || Button == TEXT("ride:up") ? -1 : 1;
		if (bAircraft && Squadron >= 0)
		{
			const int Key = AirDesk::RideStep(Out, Squadron, S.Subject.Plane, Way);
			if (Key >= 0)
			{
				RideOn(Squadron, Key);
			}
		}
		else if (!bAircraft)
		{
			const int Next = AirDesk::RideSquadronStep(S.Words.Tags, Out, Squadron, Way);
			const int Key = Next >= 0 ? AirDesk::RideStep(Out, Next, -1, 0) : -1;
			if (Key >= 0)
			{
				RideOn(Next, Key);
			}
		}
		return;
	}
	if (S.Question != 0)
	{
		return;
	}
	const std::vector<int>& Hand = S.Hand;
	if (S.bOrderWords && S.HandHas(true))
	{
		S.Ordered = Button;
		S.OrderedAt = FPlatformTime::Seconds();
	}
	if (Button == TEXT("hold")) { Order(AirParts::Wide(S.Desk.Hold(Hand))); }
	else if (Button == TEXT("breakoff")) { Order(AirParts::Wide(S.Desk.BreakOff(Hand))); }
	else if (Button == TEXT("breakoffall")) { S.Question = 2; }
	else if (Button == TEXT("staff")) { S.Question = 1; }
	else if (Button == TEXT("hunt")) { Order(AirParts::Wide(S.Desk.Hunt(Hand))); }
	else if (Button == TEXT("strafe")) { Order(AirParts::Wide(S.Desk.Strafe(Hand, S.Words.Tags))); } // (release 2, a raid on troops: his fighter groups in hand)
	else if (Button == TEXT("flares:red") || Button == TEXT("flares:green")) { Order(AirParts::Wide(S.Desk.Flares(Hand, S.Words.Tags, Button == TEXT("flares:green")))); } // (release 2, a night raid: his bomber groups in hand)
	else if (Button == TEXT("corkscrew"))
	{
		// (the same; with no bombers in hand, all of them. A moment too soon says why, where the rules would only refuse)
		const std::vector<int> Weave = S.HandHas(false) ? Hand : S.MineOf(false);
		std::string NotNow;
		for (const int Id : Weave)
		{
			const auto Found = S.Show.Groups().find(Id);
			if (Found == S.Show.Groups().end() || Found->second.bFighter)
			{
				continue;
			}
			NotNow = AirDesk::Desk::CorkscrewNotNow(Found->second);
			if (NotNow.empty())
			{
				break;
			}
		}
		if (NotNow.empty())
		{
			Order(AirParts::Wide(S.Desk.Corkscrew(Weave, S.Words.Tags)));
		}
		else
		{
			Tell(AirParts::Wide(NotNow));
		}
	}
	else if (Button == TEXT("jettison")) { Order(AirParts::Wide(S.Desk.Jettison(Hand))); }
	else if (Button == TEXT("low") || Button == TEXT("middle") || Button == TEXT("high"))
	{
		Order(AirParts::Wide(S.Desk.Band(Hand, Button == TEXT("low") ? 0 : Button == TEXT("middle") ? 1 : 2)));
	}
	else if (Button == TEXT("close") || Button == TEXT("ahead"))
	{
		// STAY CLOSE / RANGE AHEAD: over the nearest of his own bomber boxes.
		AirShow::Vec Middle;
		double Face = 0.0;
		int Box = -1;
		double Best = 1e18;
		if (!Hand.empty() && S.Show.Middle(Hand.front(), Middle, Face))
		{
			for (const int Id : S.MineOf(false))
			{
				AirShow::Vec Other;
				double OtherFace = 0.0;
				if (S.Show.Middle(Id, Other, OtherFace))
				{
					const double D = (Other.X - Middle.X) * (Other.X - Middle.X) + (Other.Y - Middle.Y) * (Other.Y - Middle.Y);
					if (D < Best)
					{
						Best = D;
						Box = Id;
					}
				}
			}
		}
		Order(AirParts::Wide(S.Desk.Escort(Hand, Box, Button == TEXT("close"))));
	}
}

void AAirBattle::SetSpeed(double Speed)
{
	FAirBattleState& S = *State;
	S.Clock.Speed = Speed;
}

void AAirBattle::Answer(bool bYes)
{
	FAirBattleState& S = *State;
	const int Asked = S.Question;
	S.Question = 0;
	if (!bYes || Asked == 0)
	{
		return; // (no question standing: nothing to answer)
	}
	Order(AirParts::Wide(Asked == 1 ? S.Desk.HandOver() : S.Desk.BreakOffAll()));
}

void AAirBattle::Finish()
{
	// CONTINUE: the scene is taken down, the table shown again; the campaign's own after-battle steps are the HUD's.
	// (release 1.6: a raid he flew himself is handed back once the table is up, with what the rules booked)
	TFunction<void(const FString&)> Hand = MoveTemp(HandBack);
	HandBack = nullptr;
	const FString Handed = EndReply;
	HideScreen();
	if (APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		AirParts::ShowFrame(Cast<ACampaignHUD>(Controller->GetHUD()), true);
		Controller->SetViewTarget(Controller->GetPawn());
		AirParts::TellCut(GetWorld());
	}
	ShowTheTable();
	if (Hand)
	{
		Hand(Handed); // (the campaign takes the raid's answer and the map shows what came of it)
	}
	Destroy();
}

void AAirBattle::WayOut(const TCHAR* Why)
{
	UE_LOG(LogTheater, Warning, TEXT("Air battle (live): %s: the raid closes with no result%s"), Why,
		HandBack ? TEXT(", the campaign's raid card back as he left it") : TEXT(""));
	EndReply.Empty(); // (TC.battleEnd was never reached: nothing is booked)
	Finish(); // (as CONTINUE: the screen down, the table up, an empty result handed back, and the scene destroyed)
}

bool AAirBattle::CampaignLiveOn()
{
	return FLandLive::RuleNow(TEXT("flyLive"));
}

bool AAirBattle::DefendOn()
{
	return FLandLive::RuleNow(TEXT("flyDefend"));
}

void AAirBattle::EndPlay(const EEndPlayReason::Type Reason)
{
	SkyFinish(false); // (a turn of the clouds painted aside: done before the stage and the meshes it touches go)
	HideScreen();
	NightEnd(); // (a raid by night: its lights being laid aside waited for, the stars taken down)
	EndTroops(); // (release 2: the column's guns stopped in their kits before the kits end: AirBattleTroops.cpp)
	if (KeptScreenPercent > 0.0f)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
		{
			Variable->Set(KeptScreenPercent, ECVF_SetByCode);
		}
		KeptScreenPercent = -1.0f;
	}
	if (Reason == EEndPlayReason::Destroyed)
	{
		ShowTheTable(); // (taken down without CONTINUE: the table still comes back as it was)
	}
	for (TPair<int32, TObjectPtr<UAudioComponent>>& Pair : Engines)
	{
		if (Pair.Value)
		{
			Pair.Value->Stop();
		}
	}
	DeepEnd(); // (row "deepsound": the loops of what burns)
	for (const FAboard& One : Aboard) // (row "shipalarm")
	{
		if (UAudioComponent* Player = One.Player.Get())
		{
			Player->Stop();
		}
	}
	Aboard.Reset();
	if (OwnEngine)
	{
		OwnEngine->Stop();
		OwnEngine = nullptr;
	}
	if (AirBed)
	{
		AirBed->Stop();
		AirBed = nullptr;
	}
	if (RadioVoice.IsValid())
	{
		RadioVoice->Stop(); // (release 2, the crew radio: a line cut as the scene goes)
	}
	if (Limiter)
	{
		UAudioMixerBlueprintLibrary::RemoveMasterSubmixEffect(this, Limiter);
		Limiter = nullptr;
	}
	if (Soundtrack.IsValid())
	{
		Soundtrack->Close();
		Soundtrack.Reset();
	}
	if (bScoreBegun)
	{
		if (ACampaignGameMode* Mode = GetWorld() ? Cast<ACampaignGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
		{
			Mode->StopBattleScore();
		}
	}
	if (Effects)
	{
		Effects->End();
		Effects.Reset();
	}
	if (Stage)
	{
		Stage->Destroy();
		Stage = nullptr;
	}
	if (GroundFx)
	{
		GroundFx->End();
		GroundFx.Reset();
	}
	GroundFxMesh.Reset();
	AirFxMesh.Reset();
	if (Eye)
	{
		Eye->Destroy();
		Eye = nullptr;
	}
	if (Reason == EEndPlayReason::Destroyed && HandBack)
	{
		// (release 1.6: his raid taken down without CONTINUE is handed back all the same, with what the rules booked at
		// its end where it reached one, or nothing: the map is never left waiting; the pre-check on 0c0f1aee)
		TFunction<void(const FString&)> Hand = MoveTemp(HandBack);
		HandBack = nullptr;
		Hand(EndReply);
	}
	Super::EndPlay(Reason);
}

void AAirBattle::ShowScreen()
{
	if (!GEngine || !GEngine->GameViewport || Screen.IsValid())
	{
		return;
	}
	Screen = SNew(SAirBattleScreen).Battle(this);
	// The words and the name tags a quarter larger than Unreal's own game-screen size, which already grows with the
	// window's height (the art director on build 1734: they were small at Brian's window; 1.3 at 1440 high and 1.24 at
	// his, so one number between). Everything on the screen grows together, so the dark plates still fit their words.
	// "-TheaterAirTextScale=" tunes it.
	float Lettering = 1.25f;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterAirTextScale="), Lettering);
	Lettering = FMath::Clamp(Lettering, 0.75f, 2.0f);
	ScreenFrame = SNew(SDPIScaler).DPIScale(Lettering)[Screen.ToSharedRef()];
	GEngine->GameViewport->AddViewportWidgetContent(ScreenFrame.ToSharedRef(), 20);
	if (APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(Screen);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Controller->SetInputMode(Mode);
		Controller->bShowMouseCursor = ShotFolder.IsEmpty();
		bOwnInput = true;
	}
}

void AAirBattle::HideScreen()
{
	if (ScreenFrame.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(ScreenFrame.ToSharedRef());
	}
	ScreenFrame.Reset();
	Screen.Reset();
	if (bOwnInput)
	{
		bOwnInput = false;
		if (APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
		{
			// (the campaign's own mode: the pointer stays in sight while a drag turns the table, and is never locked in)
			FInputModeGameAndUI Mode;
			Mode.SetHideCursorDuringCapture(false);
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			Controller->SetInputMode(Mode);
		}
	}
}

// ---- Sound -----------------------------------------------------------------------------------------------------

USoundBase* AAirBattle::SoundOf(const TCHAR* Name, bool bLoop)
{
	const FName Key(Name);
	if (TObjectPtr<USoundBase>* Found = Sounds.Find(Key))
	{
		// (a loop asked for by a take first loaded to play once: looped from now on)
		if (bLoop)
		{
			if (USoundWave* Wave = Cast<USoundWave>(Found->Get()))
			{
				Wave->bLooping = true;
			}
		}
		return Found->Get();
	}
	if (SoundsMissing.Contains(Key))
	{
		return nullptr;
	}
	// The battle pack's recordings, brought in by Tools/build_sounds.sh from Sounds/Real to /Game/Campaign/Sounds/Real.
	USoundBase* Made = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Sounds/Real/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Made)
	{
		SoundsMissing.Add(Key);
		UE_LOG(LogTheater, Display, TEXT("Air battle: the sound %s is not in /Game/Campaign/Sounds/Real (Tools/build_sounds.sh brings it in)"), Name);
		return nullptr;
	}
	if (bLoop)
	{
		if (USoundWave* Wave = Cast<USoundWave>(Made))
		{
			Wave->bLooping = true;
		}
	}
	Sounds.Add(Key, Made);
	return Made;
}

USoundAttenuation* AAirBattle::FamilyOf(const TCHAR* Name)
{
	const FName Key(Name);
	if (TObjectPtr<USoundAttenuation>* Found = Families.Find(Key))
	{
		return Found->Get();
	}
	// A distance family of the mix (mix.json distance): full loudness to `full` metres, nothing past `silent`, the top
	// taken off with distance by its lpf points.
	const TSharedPtr<FJsonObject> Family = AirParts::MixObject(Mix, FString(TEXT("distance.")) + Name);
	if (!Family.IsValid())
	{
		return nullptr;
	}
	double Full = 50.0, Silent = 1500.0;
	Family->TryGetNumberField(TEXT("full"), Full);
	Family->TryGetNumberField(TEXT("silent"), Silent);
	USoundAttenuation* Made = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& A = Made->Attenuation;
	A.bAttenuate = true;
	A.bSpatialize = true;
	A.AttenuationShape = EAttenuationShape::Sphere;
	A.AttenuationShapeExtents = FVector(Full * UnitsPerMetre, 0.0, 0.0);
	A.FalloffDistance = static_cast<float>(FMath::Max(1.0, Silent - Full) * UnitsPerMetre);
	A.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	const TArray<TSharedPtr<FJsonValue>>* Lpf = nullptr;
	if (Family->TryGetArrayField(TEXT("lpf"), Lpf) && Lpf->Num() >= 2)
	{
		// (the first point is the near one: full brightness out to it. Taking the second as the near point had every
		// gun inside 600 m cut at 4 kHz and every engine inside 3 km at 3.5 kHz, their crack and edge gone; the sound
		// director, 21 November, on the Bremen film)
		const TArray<TSharedPtr<FJsonValue>>& Near = (*Lpf)[0]->AsArray();
		const TArray<TSharedPtr<FJsonValue>>& Far = Lpf->Last()->AsArray();
		if (Near.Num() == 2 && Far.Num() == 2)
		{
			A.bAttenuateWithLPF = true;
			A.LPFRadiusMin = static_cast<float>(Near[0]->AsNumber() * UnitsPerMetre);
			A.LPFRadiusMax = static_cast<float>(Far[0]->AsNumber() * UnitsPerMetre);
			A.LPFFrequencyAtMin = static_cast<float>(Near[1]->AsNumber());
			A.LPFFrequencyAtMax = static_cast<float>(Far[1]->AsNumber());
		}
	}
	Families.Add(Key, Made);
	return Made;
}

UAudioComponent* AAirBattle::Lay(USoundBase* Played, const FVector* Where, USoundAttenuation* Family, float Volume, float From, float Priority, float PitchBy, bool bAutoDestroy)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_Lay);
	// (made, given its voice priority, and only then begun: UAudioComponent::Play hands the priority to the sound the
	// engine runs, so a priority set after the spawn, as the release 2 air patch first did, reached nothing)
	if (Where && Family && Eye)
	{
		// (past its family's silent distance from the eye, the listener: not made at all, as the engine's own spawn did not)
		const double Reach = Family->Attenuation.AttenuationShapeExtents.X + Family->Attenuation.FalloffDistance;
		if (FVector::DistSquared(*Where, Eye->GetActorLocation()) > Reach * Reach)
		{
			return nullptr;
		}
	}
	UAudioComponent* Player = UGameplayStatics::CreateSound2D(this, Played, Volume, PitchBy, 0.0f, nullptr, false, bAutoDestroy);
	if (!Player)
	{
		return nullptr;
	}
	Player->bIsUISound = false; // (CreateSound2D makes an interface sound, which would play on through a pause)
	if (Where)
	{
		Player->bAllowSpatialization = true;
		Player->AttenuationSettings = Family;
		Player->SetWorldLocation(*Where);
	}
	if (Priority > 0.0f)
	{
		Player->bOverridePriority = true;
		Player->Priority = Priority;
	}
	Player->Play(From);
	return Player;
}

UAudioComponent* AAirBattle::Sound(const TCHAR* Name, const FVector& Where, const TCHAR* Family, float Volume, float After, float Cut, float From, float Priority, double BigWithin)
{
	if (After > 0.0f)
	{
		Later.Add({ RealT + After, FName(Name), Where, FName(Family), Volume, Cut, From, BigWithin });
		return nullptr;
	}
	if (State.IsValid() && State->Deep.bOn)
	{
		// (row "deepsound", air.swap: a deeper recording in this take's place, whole and from its start)
		DeepSound::Kit& Deep = State->Deep;
		if (const DeepSound::Choice* Row = Deep.Of(Deep.Swap, AirParts::Narrow(Name)))
		{
			const std::string Take = Deep.Dice.Pick(*Row, Eye ? FVector::Dist(Where, Eye->GetActorLocation()) / UnitsPerMetre : 0.0);
			if (!Take.empty())
			{
				const FString Kin = Row->Family.empty() ? FString(Family) : AirParts::Wide(Row->Family);
				return SoundNow(*AirParts::Wide(Take), Name, Where, *Kin, Volume * static_cast<float>(FMath::Pow(10.0, Row->Db / 20.0)), 0.0f, 0.0f, Priority, FMath::Max(BigWithin, Deep.BigWithin(*Row)));
			}
		}
	}
	return SoundNow(Name, Name, Where, Family, Volume, Cut, From, Priority, BigWithin);
}

UAudioComponent* AAirBattle::SoundNow(const TCHAR* Take, const TCHAR* Moment, const FVector& Where, const TCHAR* Family, float Volume, float Cut, float From, float Priority, double BigWithin)
{
	USoundBase* Played = SoundOf(Take);
	if (!Played)
	{
		return nullptr;
	}
	// (laid on at the battle's level now: louder riding an aircraft, and as the strategy camera draws back. A big moment
	// plays at its full level and dips the rest; anything else laid on while one is dipping is laid on dipped)
	const bool bBig = BigMoment(Moment, Where) || DeepMoment(Where, BigWithin);
	UAudioComponent* Player = Lay(Played, &Where, FamilyOf(Family), Volume * MasterGain * (bBig ? 1.0f : DuckCloseGain), From, bBig ? FMath::Max(Priority, 3.5f) : Priority);
	if (Player && Cut > 0.0f)
	{
		// (only the first part of the take: the rest is the ground's echo, which the sky does not have)
		TWeakObjectPtr<UAudioComponent> Weak(Player);
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([Weak]()
		{
			if (Weak.IsValid())
			{
				Weak->FadeOut(0.08f, 0.0f);
			}
		}), Cut, false);
	}
	return Player;
}

bool AAirBattle::DeepMoment(const FVector& Where, double BigWithin)
{
	if (BigWithin <= 0.0 || !Eye || FVector::Dist(Where, Eye->GetActorLocation()) / UnitsPerMetre > BigWithin)
	{
		return false;
	}
	DuckFrom = RealT - AirParts::MixNumber(Mix, TEXT("big.attackMs"), 50.0) / 1000.0 * DuckLevel; // (as BigMoment's)
	return true;
}

bool AAirBattle::BigMoment(const TCHAR* Name, const FVector& Where)
{
	// A big moment (mix.json big): one of big.names, or a take nearer than its big.alsoWhenCloserThan. Within
	// air.bigDuck.within of the eye it dips the rest (attack, hold, release); farther off it plays but dips nothing.
	const TSharedPtr<FJsonObject> Big = AirParts::MixObject(Mix, TEXT("big"));
	if (!Big.IsValid())
	{
		return false;
	}
	const double Metres = Eye ? FVector::Dist(Where, Eye->GetActorLocation()) / UnitsPerMetre : 1e9;
	bool bBig = false;
	const TArray<TSharedPtr<FJsonValue>>* Names = nullptr;
	if (Big->TryGetArrayField(TEXT("names"), Names))
	{
		for (const TSharedPtr<FJsonValue>& One : *Names)
		{
			if (One.IsValid() && One->AsString() == Name)
			{
				bBig = true;
				break;
			}
		}
	}
	if (!bBig)
	{
		const TSharedPtr<FJsonObject> Near = AirParts::MixObject(Big, TEXT("alsoWhenCloserThan"));
		double Closer = 0.0;
		bBig = Near.IsValid() && Near->TryGetNumberField(FString(Name), Closer) && Metres < Closer;
	}
	if (bBig && Metres <= AirParts::MixNumber(Mix, TEXT("air.bigDuck.within"), 1000.0))
	{
		// (a second big moment while one is dipping carries on from where the dip stands, never back up and down again)
		const double Attack = AirParts::MixNumber(Mix, TEXT("big.attackMs"), 50.0) / 1000.0;
		DuckFrom = RealT - Attack * DuckLevel;
	}
	return bBig;
}

UAudioComponent* AAirBattle::SoundAtEye(const TCHAR* Name, float Volume, float Cut, bool bLoop, float Priority)
{
	USoundBase* Played = SoundOf(Name, bLoop);
	if (!Played || !Eye)
	{
		return nullptr;
	}
	// (unplaced, with no distance rule: heard as the mix sets it wherever the eye goes)
	UAudioComponent* Player = Lay(Played, nullptr, nullptr, Volume * MasterGain, 0.0f, Priority);
	if (Player)
	{
		if (Cut > 0.0f)
		{
			TWeakObjectPtr<UAudioComponent> Weak(Player);
			FTimerHandle Handle;
			GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([Weak]()
			{
				if (Weak.IsValid())
				{
					Weak->FadeOut(0.08f, 0.0f);
				}
			}), Cut, false);
		}
	}
	return Player;
}

// ---- The crew radio (release 2, the row flyCrewRadio; Battle/AirRadio) -------------------------------------------

USoundBase* AAirBattle::RadioOf(const FString& Take)
{
	const FName Key(*Take);
	if (TObjectPtr<USoundBase>* Found = RadioTakes.Find(Key))
	{
		return Found->Get();
	}
	if (RadioMissing.Contains(Key))
	{
		return nullptr;
	}
	// The crews' lines, made by Tools/crew_radio (Sounds/Radio/<take>.wav) and brought in by Tools/build_sounds.py.
	USoundBase* Made = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Sounds/Radio/%s.%s"), *Take, *Take), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Made)
	{
		RadioMissing.Add(Key);
		// (said for the first take missing only: with Sounds/Radio not brought in at all, every line of the battle is)
		if (RadioMissing.Num() == 1)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: the crew radio's take %s is not in /Game/Campaign/Sounds/Radio (Tools/build_sounds.py brings Sounds/Radio in): its line goes unheard, and so does any other take missing (not said again)"), *Take);
		}
		return nullptr;
	}
	RadioTakes.Add(Key, Made);
	return Made;
}

void AAirBattle::RadioTick(double Real)
{
	FAirBattleState& S = *State;
	if (!S.bRadioSun)
	{
		// (the way toward the sun the scene is lit by, turned onto the board as the eye is: the stage's, else the place's
		// hour's; a night raid has none, so no one calls a fighter out of the sun)
		const FVector Sun = S.Board.bNight ? FVector::ZeroVector : TowardSun();
		S.Radio->SetSun(AirShow::Vec(Sun.Y, Sun.X, Sun.Z));
		S.bRadioSun = true;
		// (and the mix's distances for the crews, read once the mix is: heard full within air.radio.near_m, nothing past
		// air.radio.far_m)
		S.Radio->NearM = FMath::Max(0.0, AirParts::MixNumber(Mix, TEXT("air.radio.near_m"), S.Radio->NearM));
		S.Radio->FarM = FMath::Max(S.Radio->NearM + 1.0, AirParts::MixNumber(Mix, TEXT("air.radio.far_m"), S.Radio->FarM));
	}
	// (whose radio: the aircraft clicked, else the one the close view rides, else the nearest; the director's choice)
	const int Locked = S.bLockOn ? S.LockKey : -1;
	const int Close = S.bClose ? S.Subject.Plane : -1;
	const std::vector<AirRadio::Say> Said = S.Radio->Step(S.Show, S.Show.Effects, S.Show.Eye, Locked, Close, Real);
	// Each line unplaced at the eye, as an intercom is heard: at the director's level by the eye's distance from its crew,
	// times the sound director's level for the crews (mix.json air.radio.gain), at the battle's level as every take at the
	// eye is (SoundAtEye). It dips nothing, and nothing dips it. A take not brought in is unheard, but the director keeps
	// its time all the same, so the lines about it come as they would.
	const float Level = static_cast<float>(AirParts::MixNumber(Mix, TEXT("air.radio.gain"), 1.0)) * MasterGain;
	for (const AirRadio::Say& Line : Said)
	{
		if (bListening)
		{
			UE_LOG(LogTheater, Display, TEXT("Crew radio: air %.2f, aircraft %d, %s (%s, level %.2f): \"%s\""), Line.Air, Line.Plane,
				*AirParts::Wide(Line.Seat), *AirParts::Wide(Line.Cue), Line.Gain, *AirParts::Wide(Line.Text));
		}
		USoundBase* Played = RadioOf(AirParts::Wide(Line.Take));
		if (!Played)
		{
			continue;
		}
		if (RadioVoice.IsValid())
		{
			RadioVoice->Stop(); // (one man at a time: a line still sounding past its own length is cut by the next)
		}
		RadioVoice = Lay(Played, nullptr, nullptr, static_cast<float>(Line.Gain) * Level, 0.0f, 4.0f);
	}
	if (RadioVoice.IsValid())
	{
		RadioVoice->SetVolumeMultiplier(FMath::Max(0.0f, static_cast<float>(S.Radio->Gain()) * Level));
	}
}

void AAirBattle::ListenTick()
{
	FAirBattleState& S = *State;
	const double Air = S.Show.AirNow();
	// (the first box: the raiders' first group of level bombers, as air_radio_test takes it; whoever leads its run now)
	int Box = -1;
	for (const auto& Pair : S.Show.Groups())
	{
		const AirShow::Group& G = Pair.second;
		if (!G.bFighter && G.Side == 0 && G.Strike != "dive" && G.Strike != "torpedo")
		{
			Box = G.Id;
			break;
		}
	}
	const int Lead = Box >= 0 ? S.Show.RunLead(Box) : -1;
	if (Air >= ListenFrom - 20.0 && Lead >= 0)
	{
		// (on her a little before, so the eye has settled as the recording begins; a new lead if she falls)
		if (S.bLockOn && S.LockKey != Lead)
		{
			LockOn(Lead);
		}
		else if (!S.bLockOn && (!S.bClose || S.Subject.Plane != Lead))
		{
			RideOn(Box, Lead);
		}
	}
	if (!bListening && Air >= ListenFrom)
	{
		bListening = true;
		UAudioMixerBlueprintLibrary::StartRecordingOutput(this, static_cast<float>(ListenTill - ListenFrom) + 30.0f);
		UE_LOG(LogTheater, Display, TEXT("Crew radio: listening from air %.1f s to %.1f s with aircraft %d (the first box, group %d, its run lead)."),
			Air, ListenTill, Lead, Box);
	}
	if (bListening && Air >= ListenTill)
	{
		bListening = false;
		bListenDone = true;
		const FString Name = TEXT("crew-radio-") + AirParts::Wide(S.Recording.Key);
		UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, Name, ListenFolder);
		UE_LOG(LogTheater, Display, TEXT("Crew radio: listened to air %.1f s; the recording %s.wav written to %s; quitting."), Air, *Name, *ListenFolder);
		QuitAt = RealT + 3.0;
		SetActorTickEnabled(true);
	}
}

void AAirBattle::Play(double Real)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_Play);
	THEATER_SPEED_SCOPE(AirSound);
	(void)Real;
	FAirBattleState& S = *State;
	// The sounds held for their moment (a flak burst heard after its flash).
	for (int32 K = Later.Num() - 1; K >= 0; --K)
	{
		if (RealT >= Later[K].At)
		{
			const FLater Due = Later[K];
			Later.RemoveAt(K);
			Sound(*Due.Name.ToString(), Due.Where, *Due.Family.ToString(), Due.Volume, 0.0f, Due.Cut, Due.From, 0.0f, Due.BigWithin);
		}
	}
	EngineSounds();
	if (S.Deep.bOn)
	{
		DeepFires(); // (row "deepsound")
	}
	ShipAlarms(); // (row "shipalarm")
	LightGunsHeard();
	const FVector Listener = Eye ? Eye->GetActorLocation() : FVector::ZeroVector;
	// The flak guns on the ground while a box is in their ring (mix.json air.flak: a gun every `every` seconds).
	const TSharedPtr<FJsonObject> Flak = AirParts::MixObject(Mix, TEXT("air.flak"));
	bool bInRing = false;
	for (const auto& Pair : S.Show.Groups())
	{
		if (!Pair.second.Flak.empty())
		{
			bInRing = true;
			break;
		}
	}
	if (bInRing && Flak.IsValid() && RealT >= FlakGunsAt)
	{
		double Low = 0.8, High = 2.5;
		const TArray<TSharedPtr<FJsonValue>>* Every = nullptr;
		if (Flak->TryGetArrayField(TEXT("every"), Every) && Every->Num() == 2)
		{
			Low = (*Every)[0]->AsNumber();
			High = (*Every)[1]->AsNumber();
		}
		FlakGunsAt = RealT + FMath::FRandRange(Low, High);
		const FString Gun = AirParts::MixTake(Flak, TEXT("fire"), FMath::RandRange(0, 9));
		FString FireFamily = TEXT("big_guns");
		Flak->TryGetStringField(TEXT("fireFamily"), FireFamily);
		const FVector Battery = World(S.Board.TargetX + FMath::FRandRange(-3000.0, 3000.0), S.Board.TargetY + FMath::FRandRange(-3000.0, 3000.0), 10.0);
		Sound(*Gun, Battery, *FireFamily, 1.0f);
	}
	// A fighter group passing within 300 m of the listener: one pass take for the group, the nearest plane's (mix.json air.passes).
	for (const AirShow::PlaneOut& P : S.Show.Planes())
	{
		if (!P.bFighter || !P.bShown || P.bFalling)
		{
			continue;
		}
		const FVector At = World(P.At.X, P.At.Y, P.At.Z);
		if (FVector::Dist(At, Listener) > 300.0 * UnitsPerMetre)
		{
			continue;
		}
		const double* Heard = PassHeardAt.Find(P.Group);
		if (Heard && RealT - *Heard < 6.0)
		{
			continue;
		}
		PassHeardAt.Add(P.Group, RealT);
		// (the plane's own engine passing, by its model: mix.json air.passByPlane, else fighter_pass; +1.5 dB, air.passes.
		// The ridden aircraft's group passes nobody: its engines are at the eye.)
		if (S.bClose && P.Group == S.RiddenGroup())
		{
			continue;
		}
		FString Pass;
		if (const TSharedPtr<FJsonObject> ByModel = AirParts::MixObject(Mix, TEXT("air.passByPlane")))
		{
			if (!ByModel->TryGetStringField(AirParts::Wide(P.Model), Pass))
			{
				ByModel->TryGetStringField(TEXT("*"), Pass);
			}
		}
		if (Pass.IsEmpty() || !SoundOf(*Pass))
		{
			Pass = TEXT("fighter_pass");
		}
		Sound(*Pass, At, TEXT("aircraft"), 1.19f, 0.0f, 0.0f, 0.0f, 2.0f);
	}
	AirLevels(Real);
	// The guns' tally (the Mac run's log: every gun seen firing heard).
	if (RealT >= GunTallyAt)
	{
		GunTallyAt = RealT + 20.0;
		UE_LOG(LogTheater, Display, TEXT("Air battle sound: %d bursts begun, %d takes laid on, %d takes that could not play, %d out of earshot, %d rounds heard passing; level %+.1f dB%s; air intensity %.2f, music %+.0f dB."),
			GunBursts, GunTakesLaid, GunTakesLost, GunTakesFar, CracksHeard, 20.0 * FMath::LogX(10.0, FMath::Max(1e-4, static_cast<double>(MasterGain))), S.bClose ? TEXT(" (riding)") : TEXT(""),
			AirIntensity, ScoreShownDb);
	}
}

void AAirBattle::AirLevels(double Real)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_AirLevels);
	FAirBattleState& S = *State;
	const FVector Listener = Eye ? Eye->GetActorLocation() : FVector::ZeroVector;
	// Big moments (mix.json big; BigMoment): each layer dips by its big.duckDb at the full of it, over attack, hold, release.
	DuckLevel = 0.0;
	if (DuckFrom >= 0.0)
	{
		const double Attack = FMath::Max(1e-3, AirParts::MixNumber(Mix, TEXT("big.attackMs"), 50.0) / 1000.0);
		const double Hold = AirParts::MixNumber(Mix, TEXT("big.holdMs"), 800.0) / 1000.0;
		const double Release = FMath::Max(1e-3, AirParts::MixNumber(Mix, TEXT("big.releaseMs"), 1500.0) / 1000.0);
		const double T = RealT - DuckFrom;
		DuckLevel = T < Attack ? FMath::Max(0.0, T / Attack) : T < Attack + Hold ? 1.0 : FMath::Max(0.0, 1.0 - (T - Attack - Hold) / Release);
	}
	auto Dipped = [this](const TCHAR* Layer, double Default)
	{
		return static_cast<float>(FMath::Pow(10.0, AirParts::MixNumber(Mix, FString(TEXT("big.duckDb.")) + Layer, Default) * DuckLevel / 20.0));
	};
	DuckBedGain = Dipped(TEXT("bed"), -6.0);
	DuckLoopsGain = Dipped(TEXT("loops"), -4.0);
	DuckCloseGain = Dipped(TEXT("close"), -4.0);
	DuckMusicDb = AirParts::MixNumber(Mix, TEXT("big.duckDb.music"), -6.0) * DuckLevel;
	// The battle's end (mix.json music.end): the battle sounds come down under the stinger, stingerDucksAllDb over
	// battleSoundsFade seconds from the over line.
	if (S.bOver)
	{
		const float Under = static_cast<float>(FMath::Pow(10.0, AirParts::MixNumber(Mix, TEXT("music.end.stingerDucksAllDb"), -10.0) / 20.0));
		const double Over = FMath::Max(0.1, AirParts::MixNumber(Mix, TEXT("music.end.battleSoundsFade"), 4.0));
		EndGain = FMath::Max(Under, EndGain - static_cast<float>((1.0 - Under) * Real / Over));
	}
	// The battle's level: riding an aircraft, the close view's (air.closeView.masterDb); else by how far the strategy
	// camera stands from the fight (air.masterDbByCameraDistance, metres to dB, straight lines between).
	double Db = 0.0;
	if (S.bClose)
	{
		Db = AirParts::MixNumber(Mix, TEXT("air.closeView.masterDb"), 3.0);
	}
	else
	{
		double Nearest = 1e12;
		for (const auto& Pair : S.Show.Groups())
		{
			AirShow::Vec Middle;
			double Face = 0.0;
			if (Pair.second.Doing != AirShow::Act::Down && Pair.second.Doing != AirShow::Act::Idle && S.Show.Middle(Pair.first, Middle, Face))
			{
				Nearest = FMath::Min(Nearest, FVector::Dist(World(Middle.X, Middle.Y, Middle.Z), Listener) / UnitsPerMetre);
			}
		}
		const TArray<TSharedPtr<FJsonValue>>* DbTable = nullptr;
		if (Nearest < 1e11 && AirParts::MixObject(Mix, TEXT("air")).IsValid() && AirParts::MixObject(Mix, TEXT("air"))->TryGetArrayField(TEXT("masterDbByCameraDistance"), DbTable) && DbTable->Num() >= 2)
		{
			for (int32 K = 0; K < DbTable->Num(); ++K)
			{
				const TArray<TSharedPtr<FJsonValue>>& Row = (*DbTable)[K]->AsArray();
				const double M = Row[0]->AsNumber(), D = Row[1]->AsNumber();
				if (K == 0 && Nearest <= M)
				{
					Db = D;
					break;
				}
				if (K == DbTable->Num() - 1)
				{
					Db = D;
					break;
				}
				const TArray<TSharedPtr<FJsonValue>>& Next = (*DbTable)[K + 1]->AsArray();
				const double M2 = Next[0]->AsNumber(), D2 = Next[1]->AsNumber();
				if (Nearest <= M2)
				{
					Db = D + (D2 - D) * (Nearest - M) / FMath::Max(1.0, M2 - M);
					break;
				}
			}
		}
	}
	// (eased by the clock, about a second to settle as the mix has it, so a cut does not jump the whole battle's level,
	// whatever the frame rate)
	// (and stood back while Brian's recording plays, row "layeredscore": 1 otherwise)
	const float Want = static_cast<float>(FMath::Pow(10.0, Db / 20.0)) * FMath::Min(EndGain, Soundtrack.IsValid() ? Soundtrack->BackShare() : 1.0f);
	MasterGain += (Want - MasterGain) * static_cast<float>(1.0 - FMath::Exp(-FMath::Clamp(Real, 0.0, 0.25) / 0.33));

	// The ridden aircraft's own engines (air.closeView.bed): its air.loops take, unplaced at the eye, gainDb over
	// the rest. A bomber's heard through its airframe (lpfHz); a fighter's, ridden from behind it, open. A bomber
	// recorded from inside (bed.interior) plays that recording, open, at interiorGainDb instead.
	int32 Ridden = -1;
	FString OwnLoop;
	bool bOwnBomber = false;
	bool bOwnInterior = false;
	float OwnLive = 1.0f;
	if (S.bClose)
	{
		for (const AirShow::PlaneOut& P : S.Show.Planes())
		{
			if (P.Key == S.Subject.Plane && !P.bFalling && P.bShown)
			{
				Ridden = P.Key;
				bOwnBomber = !P.bFighter;
				const FString RiddenModel = AirParts::Wide(P.Model);
				OwnLoop = EngineLoop(RiddenModel);
				// (inside a B-17: two real recordings from inside one in flight, Brian's Goods of 22 Nov; a model not
				// listed, or no take of its list yet in the game, keeps its drone through the filter)
				if (bOwnBomber)
				{
					const TCHAR* Own = RiddenModel == TEXT("B17") ? TEXT("B-17") : RiddenModel == TEXT("B24") ? TEXT("B-24") : nullptr;
					const TSharedPtr<FJsonObject> Inside = AirParts::MixObject(Mix, TEXT("air.closeView.bed.interior"));
					// (one take or a list: from a list, one per ridden bomber by its key, so two bombers ridden in turn
					// are heard from inside two aircraft; a take not yet built into the game gives way to the next)
					const TArray<TSharedPtr<FJsonValue>>* InsideTakes = nullptr;
					const int32 InsideCount = Own && Inside.IsValid() && Inside->TryGetArrayField(Own, InsideTakes) ? InsideTakes->Num() : 1;
					for (int32 InsideTry = 0; Own && InsideTry < InsideCount; ++InsideTry)
					{
						const FString InsideTake = AirParts::MixTake(Inside, Own, P.Key + InsideTry);
						if (!InsideTake.IsEmpty() && SoundOf(*InsideTake, true))
						{
							OwnLoop = InsideTake;
							bOwnInterior = true;
							break;
						}
					}
				}
				// (its dead engines: the drone down by 10 log10(left / engines), air.engineLost; none left, a whisper)
				int32 Left = 0, All = 1;
				OwnLive = FMath::Max(0.3f, AirParts::LiveEngines(P.Model, P.bFighter, P.DeadEngines, Left, All));
				break;
			}
		}
	}
	const float BedGain = static_cast<float>(FMath::Pow(10.0, (bOwnInterior ? AirParts::MixNumber(Mix, TEXT("air.closeView.bed.interiorGainDb"), 2.0)
		: AirParts::MixNumber(Mix, TEXT("air.closeView.bed.gainDb"), 6.0)) / 20.0));
	if (Ridden != OwnEngineFor)
	{
		if (OwnEngine)
		{
			OwnEngine->FadeOut(0.4f, 0.0f);
			OwnEngine = nullptr;
		}
		OwnEngineFor = Ridden;
		if (Ridden >= 0 && !OwnLoop.IsEmpty())
		{
			OwnEngine = SoundAtEye(*OwnLoop, BedGain, 0.0f, true, 4.0f);
			if (OwnEngine)
			{
				if (bOwnBomber && !bOwnInterior)
				{
					OwnEngine->SetLowPassFilterEnabled(true);
					OwnEngine->SetLowPassFilterFrequency(static_cast<float>(AirParts::MixNumber(Mix, TEXT("air.closeView.bed.lpfHz"), 200.0)));
				}
			}
		}
	}
	else if (OwnEngine)
	{
		OwnEngine->SetVolumeMultiplier(BedGain * MasterGain * DuckBedGain * OwnLive);
	}

	// The far air bed (beds.list's air row: air_battle_far_loop), unplaced, by the share of the battle's groups in a
	// fight (air.intensity), eased over a few seconds: in from 0 at `in` to full at `full`, at its gainDb.
	int32 Groups = 0, Fighting = 0;
	for (const auto& Pair : S.Show.Groups())
	{
		if (Pair.second.Doing == AirShow::Act::Down || Pair.second.Doing == AirShow::Act::Idle)
		{
			continue;
		}
		++Groups;
		Fighting += Pair.second.Doing == AirShow::Act::Fight ? 1 : 0;
	}
	const double Share = Groups > 0 ? static_cast<double>(Fighting) / Groups : 0.0;
	// (rising over intensity.rise seconds, falling over intensity.fall: a fight calms slowly, as in a film)
	const double Tau = FMath::Max(0.05, AirParts::MixNumber(Mix, Share > AirIntensity ? TEXT("intensity.rise") : TEXT("intensity.fall"), Share > AirIntensity ? 1.5 : 10.0));
	AirIntensity += (Share - AirIntensity) * (1.0 - FMath::Exp(-FMath::Clamp(Real, 0.0, 0.25) / Tau));
	double In = 0.02, Full = 0.15, BedDb = -12.0;
	FString BedTake = TEXT("air_battle_far_loop");
	const TArray<TSharedPtr<FJsonValue>>* Beds = nullptr;
	if (const TSharedPtr<FJsonObject> BedsAt = AirParts::MixObject(Mix, TEXT("beds")); BedsAt.IsValid() && BedsAt->TryGetArrayField(TEXT("list"), Beds))
	{
		for (const TSharedPtr<FJsonValue>& Row : *Beds)
		{
			const TSharedPtr<FJsonObject>* Bed = nullptr;
			bool bAir = false;
			if (Row->TryGetObject(Bed) && (*Bed)->TryGetBoolField(TEXT("air"), bAir) && bAir)
			{
				(*Bed)->TryGetStringField(TEXT("name"), BedTake);
				(*Bed)->TryGetNumberField(TEXT("in"), In);
				(*Bed)->TryGetNumberField(TEXT("full"), Full);
				(*Bed)->TryGetNumberField(TEXT("gainDb"), BedDb);
				break;
			}
		}
	}
	const float BedLevel = static_cast<float>(FMath::Clamp((AirIntensity - In) / FMath::Max(0.01, Full - In), 0.0, 1.0) * FMath::Pow(10.0, BedDb / 20.0));
	if (!AirBed && BedLevel > 0.001f)
	{
		// (begun at its level, never at nothing: a sound begun silent can be set aside by the engine and not come back)
		AirBed = SoundAtEye(*BedTake, BedLevel, 0.0f, true, 2.0f);
	}
	if (AirBed)
	{
		AirBed->SetVolumeMultiplier(FMath::Max(0.0001f, BedLevel * MasterGain * DuckBedGain));
	}
	PlaySoundtrack(Real);
	BattleScore(Real);
}

void AAirBattle::PlaySoundtrack(double Real)
{
	// Release 2, rows "layeredscore" and "battleair" (Battle/BattleSoundtrack.h): the battle's layered music, in place of
	// Zero Hour and what follows it (BattleScore below then does nothing), and its background, told how the battle
	// stands. With both off nothing is made and nothing here is heard.
	if (!Soundtrack.IsValid())
	{
		if (!FBattleSoundtrack::IsWanted())
		{
			return;
		}
		Soundtrack = MakeShared<FBattleSoundtrack>();
	}
	FAirBattleState& S = *State;
	FBattleSoundtrack::FTold Told;
	Told.Around.Where = BattleAtmosphere::Scene::Air;
	Told.Around.bMet = S.Desk.Head().Contact >= 0.0;
	Told.Around.bOver = S.bOver;
	Told.Around.Meter = AirIntensity;
	const FVector EyeNow = Eye ? Eye->GetActorLocation() : FVector::ZeroVector;
	double Nearest = 1e12;
	int32 Bombers = 0;
	for (const AirShow::PlaneOut& P : S.Show.Planes())
	{
		if (!P.bShown || P.bFalling || P.bOnGround)
		{
			continue;
		}
		Bombers += P.bFighter ? 0 : 1;
		Nearest = FMath::Min(Nearest, FVector::DistSquared(World(P.At.X, P.At.Y, P.At.Z), EyeNow));
	}
	StreamWhole = FMath::Max(StreamWhole, Bombers);
	// (a handful of bombers is no stream: a dozen and more, all still there, are a whole one)
	Told.Around.Stream = StreamWhole > 0 ? static_cast<double>(Bombers) / FMath::Max(12, StreamWhole) : 0.0;
	Told.Around.Far = FMath::Sqrt(Nearest) / UnitsPerMetre;
	const int32 Bursts = S.Show.Checked().FlakBursts;
	FlakHeat = FlakHeat * FMath::Exp(-FMath::Clamp(Real, 0.0, 0.25) / 4.0) + FMath::Max(0, Bursts - FlakTold);
	FlakTold = Bursts;
	Told.Around.Bursts = 1.0 - FMath::Exp(-FlakHeat / 6.0);
	Told.OwnBreak = S.Words.MyBar;
	Told.EnemyBreak = S.Words.TheirBar;
	if (S.bOver && S.OverRealT >= AirParts::MixNumber(Mix, TEXT("music.end.stingerAfter"), 1.0))
	{
		const int32 Won = AirFeed::SideOf(S.Desk.Winner());
		Told.Ended = Won < 0 ? BattleScore::Result::Nobody : Won == S.Desk.MySideIndex() ? BattleScore::Result::Won : BattleScore::Result::Lost;
	}
	Told.DipDb = DuckMusicDb;
	Soundtrack->Tick(this, Told, Real);
}

void AAirBattle::BattleScore(double Real)
{
	// The battle's music (mix.json music; Brian's stamps of 19 November): Zero Hour until first contact, crossfading into
	// the battle's piece at onContact.db; down to thickOfIt.db while the air battle's meter is over its mark, back to
	// lull.db when it has stayed under the lull's mark long enough; nearBreak.db while either side is three quarters of
	// the way to breaking off; dipped by a big moment; at the end the stinger, The Field Is Ours or The Line Gives Way.
	// (The map's moods wait while it plays: ACampaignGameMode::BeginBattleScore.)
	FAirBattleState& S = *State;
	ACampaignGameMode* Mode = GetWorld() ? Cast<ACampaignGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
	if (!Mode || !Mix.IsValid() || (Soundtrack.IsValid() && Soundtrack->HasMusic()))
	{
		return;
	}
	if (!bScoreBegun)
	{
		bScoreBegun = true;
		ScoreWantDb = ScoreShownDb = AirParts::MixNumber(Mix, TEXT("music.beforeContact.db"), 0.0);
		Mode->BeginBattleScore();
	}
	if (!bScoreContact && S.Desk.Head().Contact >= 0.0)
	{
		bScoreContact = true;
		ScoreWantDb = ScoreShownDb = AirParts::MixNumber(Mix, TEXT("music.onContact.db"), -8.0);
		Mode->BattleScoreContact(static_cast<float>(ScoreShownDb + DuckMusicDb), static_cast<float>(AirParts::MixNumber(Mix, TEXT("music.onContact.fromBeforeContact.crossfade"), 3.0)));
	}
	if (bScoreContact && !S.bOver)
	{
		double Want = ScoreWantDb, Fade = 3.0;
		double LullUnder = 0.3, LullFor = 15.0;
		const TArray<TSharedPtr<FJsonValue>>* Under = nullptr;
		if (const TSharedPtr<FJsonObject> Lull = AirParts::MixObject(Mix, TEXT("music.lull")); Lull.IsValid() && Lull->TryGetArrayField(TEXT("whenIntensityUnderFor"), Under) && Under->Num() == 2)
		{
			LullUnder = (*Under)[0]->AsNumber();
			LullFor = (*Under)[1]->AsNumber();
		}
		if (AirIntensity > AirParts::MixNumber(Mix, TEXT("music.thickOfIt.whenIntensityOver"), 0.6))
		{
			Want = AirParts::MixNumber(Mix, TEXT("music.thickOfIt.db"), -18.0);
			Fade = AirParts::MixNumber(Mix, TEXT("music.thickOfIt.fade"), 4.0);
			LullSince = -1.0;
		}
		else if (AirIntensity < LullUnder)
		{
			LullSince = LullSince < 0.0 ? RealT : LullSince;
			if (RealT - LullSince >= LullFor)
			{
				Want = AirParts::MixNumber(Mix, TEXT("music.lull.db"), -8.0);
				Fade = AirParts::MixNumber(Mix, TEXT("music.lull.fade"), 6.0);
			}
		}
		else
		{
			LullSince = -1.0;
		}
		// (the swing of the battle: either side three quarters of the way to breaking off)
		if (FMath::Max(S.Words.MyBar, S.Words.TheirBar) >= 0.75)
		{
			Want = AirParts::MixNumber(Mix, TEXT("music.nearBreak.db"), -4.0);
			Fade = AirParts::MixNumber(Mix, TEXT("music.nearBreak.fade"), 3.0);
		}
		if (FMath::Abs(Want - ScoreWantDb) > 0.01)
		{
			ScoreRampDbPerS = FMath::Abs(Want - ScoreShownDb) / FMath::Max(0.1, Fade);
			ScoreWantDb = Want;
		}
	}
	// (the level eased toward its mark at the rule's own fade, in straight dB)
	const double Step = ScoreRampDbPerS * FMath::Clamp(Real, 0.0, 0.25);
	ScoreShownDb = ScoreShownDb < ScoreWantDb ? FMath::Min(ScoreWantDb, ScoreShownDb + Step) : FMath::Max(ScoreWantDb, ScoreShownDb - Step);
	if (!S.bOver)
	{
		Mode->SetBattleScoreLevel(static_cast<float>(ScoreShownDb + DuckMusicDb), 0.1f);
	}
	if (S.bOver && !bScoreEnded && S.OverRealT >= AirParts::MixNumber(Mix, TEXT("music.end.stingerAfter"), 1.0))
	{
		bScoreEnded = true;
		const int32 Won = AirFeed::SideOf(S.Desk.Winner()); // (release 1.5: the after card's side once it is read)
		Mode->EndBattleScore(Won < 0 ? -1 : Won == S.Desk.MySideIndex() ? 1 : 0);
	}
}

FString AAirBattle::EngineLoop(const FString& Model)
{
	// An aircraft's own engines by its model (mix.json air.loops): the B-17 and the B-24 their own drones, the Stuka
	// its own; other four-engined and twin-engined bombers theirs; every fighter, and the carriers' single-engined
	// bombers, which have no recording of their own, the fighter's. A take not yet in the game gives way to its kind's.
	const TSharedPtr<FJsonObject> Loops = AirParts::MixObject(Mix, TEXT("air.loops"));
	if (!Loops.IsValid())
	{
		return FString();
	}
	const bool bFour = Model == TEXT("Lancaster") || Model == TEXT("Halifax") || Model == TEXT("B24");
	// (the SM.79's three engines among the twins, as mix.json's note has her; the plain bomber in any nation's paint,
	// "Bomber:UK", and the rules' new bombers, 23 November, before or after their models are in)
	const bool bTwin = Model == TEXT("He111") || Model == TEXT("Betty") || Model == TEXT("G4M") || Model == TEXT("Nell") || Model == TEXT("G3M")
		|| Model == TEXT("SM79") || Model == TEXT("SM.79") || Model == TEXT("Wellington") || Model == TEXT("Pe2") || Model == TEXT("Pe-2")
		|| Model == TEXT("LeO451") || Model == TEXT("LeO 451") || Model.StartsWith(TEXT("Bomber"));
	const TCHAR* Kind = bFour ? TEXT("fourEngined") : bTwin ? TEXT("twinEngined") : TEXT("fighter");
	const TCHAR* Own = Model == TEXT("B17") ? TEXT("B-17") : Model == TEXT("B24") ? TEXT("B-24") : Model == TEXT("Stuka") ? TEXT("Ju 87") : nullptr;
	FString Loop;
	if (Own && Loops->TryGetStringField(Own, Loop) && SoundOf(*Loop, true))
	{
		return Loop;
	}
	Loop.Reset();
	Loops->TryGetStringField(Kind, Loop);
	return Loop;
}

void AAirBattle::EngineSounds()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_EngineSounds);
	FAirBattleState& S = *State;
	const TSharedPtr<FJsonObject> Loops = AirParts::MixObject(Mix, TEXT("air.loops"));
	if (!Loops.IsValid())
	{
		return;
	}
	// Each formation's own engines at its middle, by its model (mix.json air.loops, SKY.cues.engines): the B-17 its
	// own drone; four-engined and twin-engined bombers theirs; every fighter, and the carriers' single-engined
	// bombers, which have no recording of their own, the fighter's.
	// (its drone as its engines stand, air.engineLost: 10 log10 of the engines turning over the most it has flown with,
	// so a box that loses aircraft and engines grows thinner; a formation with none left, a whisper)
	TMap<int32, int32> Turning;
	for (const AirShow::PlaneOut& P : S.Show.Planes())
	{
		if (P.bShown && !P.bFalling)
		{
			int32 Left = 0, All = 1;
			AirParts::LiveEngines(P.Model, P.bFighter, P.DeadEngines, Left, All);
			Turning.FindOrAdd(P.Group) += Left;
		}
	}
	for (const auto& Pair : S.Show.Groups())
	{
		const AirShow::Group& G = Pair.second;
		TObjectPtr<UAudioComponent>* Have = Engines.Find(G.Id);
		AirShow::Vec Middle;
		double Face = 0.0;
		const bool bFlying = G.Doing != AirShow::Act::Down && G.Doing != AirShow::Act::Idle && S.Show.Middle(G.Id, Middle, Face);
		if (!bFlying)
		{
			if (Have && *Have)
			{
				(*Have)->FadeOut(2.0f, 0.0f);
				Engines.Remove(G.Id);
				EngineKind.Remove(G.Id);
			}
			continue;
		}
		const FString Loop = EngineLoop(AirParts::Wide(G.Model));
		if (Have)
		{
			const FName* Was = EngineKind.Find(G.Id);
			if (!Was || *Was != FName(*Loop))
			{
				// (a group first seen with the place's stand-in model, its own named since: its own engines)
				if (*Have)
				{
					(*Have)->FadeOut(1.0f, 0.0f);
				}
				Engines.Remove(G.Id);
				EngineKind.Remove(G.Id);
				Have = nullptr;
			}
		}
		if (!Have)
		{
			USoundBase* Played = Loop.IsEmpty() ? nullptr : SoundOf(*Loop, true);
			if (!Played)
			{
				EngineKind.Add(G.Id, FName(*Loop));
				Engines.Add(G.Id, nullptr);
				continue;
			}
			// (in the mix's family for formation loops, air.loopsFamily: heard out to 14 km, where the aircraft family is
			// silent at 6. Past it, not begun, and tried again as the formation comes nearer: before, a formation that
			// began out of earshot stayed silent all battle)
			FString LoopsFamily = TEXT("air_far");
			if (const TSharedPtr<FJsonObject> Air = AirParts::MixObject(Mix, TEXT("air")))
			{
				Air->TryGetStringField(TEXT("loopsFamily"), LoopsFamily);
			}
			USoundAttenuation* Family = FamilyOf(*LoopsFamily);
			const FVector Where = World(Middle.X, Middle.Y, Middle.Z);
			const float Loud = static_cast<float>(FMath::Pow(10.0, AirParts::MixNumber(Mix, TEXT("air.groupLoopDb"), 0.0) / 20.0)) * MasterGain * DuckLoopsGain;
			UAudioComponent* Player = Lay(Played, &Where, Family ? Family : FamilyOf(TEXT("aircraft")), Loud, 0.0f, 2.0f,
				G.bFighter ? 1.0f : 0.97f + 0.06f * static_cast<float>(G.Id % 3) / 2.0f, false);
			if (Player)
			{
				EngineKind.Add(G.Id, FName(*Loop));
				Engines.Add(G.Id, Player);
			}
			continue;
		}
		if (*Have)
		{
			(*Have)->SetWorldLocation(World(Middle.X, Middle.Y, Middle.Z));
			const int32 Spinning = Turning.FindRef(G.Id);
			int32& Most = GroupEnginesMost.FindOrAdd(G.Id);
			Most = FMath::Max(Most, Spinning);
			const float Live = Most > 0 ? FMath::Max(0.3f, FMath::Sqrt(static_cast<float>(Spinning) / static_cast<float>(Most))) : 1.0f;
			(*Have)->SetVolumeMultiplier(static_cast<float>(FMath::Pow(10.0, AirParts::MixNumber(Mix, TEXT("air.groupLoopDb"), 0.0) / 20.0)) * MasterGain * DuckLoopsGain * Live);
		}
	}
}

// ---- The picture run -------------------------------------------------------------------------------------------

void AAirBattle::StrategyShotLog(const FString& Name) const
{
	// (what the strategy picture framed: the art director measures its aircraft; this says where they stood from the
	// look, so a picture of empty sky can be told from a look on aircraft hidden in cloud or too small to see)
	if (!State.IsValid() || !Eye)
	{
		return;
	}
	const double U = UnitsPerMetre;
	int32 Shown = 0, Within = 0;
	double Nearest = 1e18;
	for (const AirShow::PlaneOut& P : State->Show.Planes())
	{
		if (!P.bShown || P.bFalling || P.bOnGround)
		{
			continue;
		}
		++Shown;
		const double Far = FVector::Dist(World(P.At.X, P.At.Y, P.At.Z), LookAt) / U;
		Nearest = FMath::Min(Nearest, Far);
		Within += Far < 600.0 ? 1 : 0;
	}
	const double Pixels = StrategySpan > 0.0 ? StrategySpan * 1920.0 / (2.0 * FMath::Tan(FMath::DegreesToRadians(27.5)) * FMath::Max(1.0, StrategyAway)) : 0.0;
	UE_LOG(LogTheater, Display, TEXT("Air battle: strategy picture %s: %d groups framed, %.0f m off for a middle span of %.1f m (about %.0f pixels across at 1920); of %d aircraft shown the nearest %.0f m from the look, %d within 600 m of it; the eye %.0f m up."),
		*Name, StrategyGroups, StrategyAway, StrategySpan, Pixels, Shown, Nearest > 1e17 ? -1.0 : Nearest, Within, Eye->GetActorLocation().Z / U);
}

void AAirBattle::TakeShots(double Real)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_TakeShots);
	THEATER_SPEED_SCOPE(AirPictures);
	(void)Real;
	if (ShotFolder.IsEmpty() || QuitAt >= 0.0)
	{
		return;
	}
	FAirBattleState& S = *State;
	// The flyover's own pictures, one in each of its shots, on its own clock.
	if (S.bFlying && S.GlideT < 0.0)
	{
		const double RaidSeconds = S.Fly.RaidEnds(), TargetSeconds = AirDesk::Flyover::TargetLong;
		const struct { const TCHAR* Name; double At; bool bGuard; } FlyShots[] = {
			{ TEXT("00-flyover-raid"), 3.0, false }, { TEXT("00-flyover-target"), RaidSeconds + 2.5, false }, { TEXT("00-flyover-guard"), RaidSeconds + TargetSeconds + 2.0, true } };
		for (int32 K = 0; K < 3; ++K)
		{
			// (the third: the guard's, or the staged climb's or scramble's where the row "flyClimbShot" gives one)
			if ((S.FlyPictures & (1 << K)) == 0 && S.FlyT >= FlyShots[K].At && (!FlyShots[K].bGuard || S.Fly.GuardGroup() >= 0 || S.Fly.Climbing()))
			{
				S.FlyPictures |= 1 << K;
				FScreenshotRequest::RequestScreenshot(FPaths::Combine(ShotFolder, AirParts::Wide(S.Recording.Key) + TEXT("-") + FlyShots[K].Name + TEXT(".png")), true, false);
				if (FilmCritic::On()) { FilmCritic::Still(FlyShots[K].Name); } // film critic: the still's camera (and a strip after it)
				++ShotsTaken;
			}
		}
	}
	// (the parachutes picture's moment: three or more open canopies shown within 1.5 km of one of them)
	if (ChutesRealT < 0.0)
	{
		TArray<FVector> Open;
		for (const AirShow::Thing& T : S.Show.Things())
		{
			if (T.Kind == AirShow::ThingKind::Chute && T.bOpen && T.Man.Down < 0.0)
			{
				Open.Add(World(T.At.X, T.At.Y, T.At.Z));
			}
		}
		for (const FVector& One : Open)
		{
			FVector Sum = FVector::ZeroVector;
			int32 Count = 0;
			for (const FVector& Other : Open)
			{
				if (FVector::Dist(One, Other) < 1500.0 * UnitsPerMetre)
				{
					Sum += Other;
					++Count;
				}
			}
			if (Count >= 3)
			{
				ChutesRealT = RealT;
				ChutesWorld = Sum / Count;
				break;
			}
		}
	}
	// (the picture of an engine dying, Battle/AirDiesShot.h; the row "An engine dies where you can see it" on. Once the
	// formations have met, the first bomber seen to lose her first engine while the eye is no other picture's, and none
	// is due within DiesClear real seconds, has the ride's eye at once, on the side of the dead engine. Her picture is
	// taken AirDiesShot::After air seconds on if her wing is down toward it and its airscrew's blades are seen; if
	// not, or if she falls or the ride leaves her first, she is let go and the next one's death is looked for.)
	{
		bool bDiesWanted = false;
		bool bEyeFree = MetRealT >= 0.0 && DiesRealT < 0.0 && S.Show.EngineOut() && !S.bClose && ShipsLook < 0 && GunsLook < 0 && !bChutesLook;
		for (const FShot& Shot : Shots)
		{
			if (Shot.bDies)
			{
				bDiesWanted = !Shot.bTaken;
				continue;
			}
			const double OtherBase = Shot.bGuns ? GunsRealT : Shot.bShips ? ShipRealT : Shot.bChutes ? ChutesRealT : MetRealT;
			if (!Shot.bTaken && OtherBase >= 0.0 && OtherBase + Shot.At < RealT + DiesClear)
			{
				bEyeFree = false;
			}
		}
		bDiesTake = false;
		AirDiesShot::Found Got;
		if (S.DiesWatch.See(S.Show.Planes(), S.Show.AirNow(), bDiesWanted && bEyeFree, Got))
		{
			S.DiesOf = Got;
			DiesRealT = RealT;
			DiesEyeKey = Got.Key;
			DiesEyeHand = Got.Hand;
			RideOn(Got.Group, Got.Key);
			CloseOffAt = -1.0; // (a ride held from an earlier picture must not take this one off before it is taken)
			UE_LOG(LogTheater, Display, TEXT("Air battle: engine dies picture: the eye on key %d as engine %d of %d dies, on its %s; its picture %.1f air seconds on."),
				Got.Key, Got.Engine, Got.Engines, Got.Hand > 0.0 ? TEXT("right") : TEXT("left"), AirDiesShot::After(S.Show));
		}
		else if (bDiesWanted && DiesRealT >= 0.0)
		{
			double Toward = 0.0, Turned = -2.0;
			AirDiesShot::Step Do = AirDiesShot::Due(S.Show.Planes(), S.DiesOf, S.Show.AirNow(), AirDiesShot::After(S.Show), Toward, Turned);
			if (!S.bClose || S.Subject.Plane != S.DiesOf.Key)
			{
				Do = AirDiesShot::Step::LetGo; // (the ride is no longer hers)
			}
			if (Do == AirDiesShot::Step::Take)
			{
				bDiesTake = true;
				UE_LOG(LogTheater, Display, TEXT("Air battle: engine dies picture on key %d: her wing %.1f degrees down toward the dead engine, its blades %.0f degrees round since they showed."),
					S.DiesOf.Key, Toward, Turned);
			}
			else if (Do == AirDiesShot::Step::LetGo)
			{
				UE_LOG(LogTheater, Display, TEXT("Air battle: engine dies picture: key %d let go (fallen, out of sight, her bay open, the ride gone from her, or no run down to see: her wing %.1f degrees, its airscrew %.0f); the next is looked for."),
					S.DiesOf.Key, Toward, Turned);
				S.DiesWatch.Again();
				DiesRealT = -1.0;
				const bool bHers = S.bClose && S.Subject.Plane == S.DiesOf.Key;
				DiesEyeKey = INDEX_NONE;
				if (bHers)
				{
					Press(TEXT("ride"));
					CloseOffAt = -1.0;
				}
			}
		}
	}
	for (FShot& Shot : Shots)
	{
		if (Shot.bTaken)
		{
			continue;
		}
		const double Base = Shot.bGuns ? GunsRealT : Shot.bShips ? ShipRealT : Shot.bChutes ? ChutesRealT : Shot.bDies ? DiesRealT : MetRealT;
		if (Base < 0.0)
		{
			// (the approach is taken before the formations meet: the clock's x10 brings them together in some 20 s;
			// after the flyover, when there is one)
			if (Shot.At < 0.0 && !Shot.bShips && !Shot.bGuns && !S.bFlying && RealT >= FMath::Max(8.0, S.FlyEndRealT + 4.0))
			{
				Shot.bTaken = true;
				FScreenshotRequest::RequestScreenshot(FPaths::Combine(ShotFolder, AirParts::Wide(S.Recording.Key) + TEXT("-") + Shot.Name + TEXT(".png")), true, false);
				if (FilmCritic::On()) { FilmCritic::Still(Shot.Name); } // film critic: the still's camera (and a strip after it)
				++ShotsTaken;
				StrategyShotLog(Shot.Name);
			}
			continue;
		}
		const double Due = Base + Shot.At;
		// (the engine-dies picture holds the eye from every other until it is taken or let go, and is itself taken only
		// at its moment, found above)
		if (!Shot.bDies && DiesEyeKey != INDEX_NONE && RealT >= Due - 2.0)
		{
			Shot.At = RealT + 2.0 - Base;
			continue;
		}
		if (Shot.bDies && !bDiesTake)
		{
			continue;
		}
		if (((Shot.bClose && ShipsLook >= 0) || (!Shot.bGuns && GunsLook >= 0) || (Shot.bGuns && ShipsLook >= 0) || (!Shot.bChutes && bChutesLook)
			|| (Shot.bChutes && (ShipsLook >= 0 || GunsLook >= 0))) && RealT >= Due - 1.5)
		{
			// (the ships picture holds the eye: a ride picture due now waits until two seconds after it; the guns fire
			// back picture holds it from every other, and waits for the ships picture)
			Shot.At = RealT + 2.0 - Base;
			continue;
		}
		if (Shot.bScrew && ScrewEyeKey == INDEX_NONE && RealT >= Due - 1.5)
		{
			// (an aircraft flying with an engine out, a bomber before a fighter: its airscrew windmilling, or stopped
			// edge-on when feathered; none yet, it waits, and after 400 real seconds of none there is no picture)
			const AirShow::PlaneOut* Pick = nullptr;
			for (const AirShow::PlaneOut& P : S.Show.Planes())
			{
				if (P.bShown && !P.bFalling && !P.bOnGround && !P.DeadEngines.empty() && (!Pick || (Pick->bFighter && !P.bFighter)))
				{
					Pick = &P;
				}
			}
			if (!Pick)
			{
				if (RealT > Base + 400.0)
				{
					Shot.bTaken = true;
					UE_LOG(LogTheater, Display, TEXT("Air battle: dead engine picture: no aircraft flew on with an engine out, so none taken."));
				}
				else
				{
					Shot.At = RealT + 2.0 - Base;
				}
				continue;
			}
			int32 Left = 0, All = 0;
			AirParts::LiveEngines(Pick->Model, Pick->bFighter, Pick->DeadEngines, Left, All);
			// (engines numbered from the left, as the B-17's 1 to 4 are: the first dead one's side)
			ScrewEyeKey = Pick->Key;
			ScrewEyeHand = All > 1 && Pick->DeadEngines.front() * 2 <= All ? -1.0 : 1.0;
			RideOn(Pick->Group, Pick->Key);
			CloseOffAt = -1.0; // (a ride held from an earlier picture must not take this one off before it is taken)
			UE_LOG(LogTheater, Display, TEXT("Air battle: dead engine picture on %s (key %d): engine %d of %d out, its airscrew %s; the eye on its %s."),
				*AirParts::Wide(Pick->Model), Pick->Key, Pick->DeadEngines.front(), All, Pick->bFeathered ? TEXT("stopped") : TEXT("windmilling"), ScrewEyeHand > 0.0 ? TEXT("right") : TEXT("left"));
		}
		if (Shot.bChutes && !bChutesLook && RealT >= Due - 2.0)
		{
			if (S.bClose)
			{
				Press(TEXT("ride"));
				CloseOffAt = -1.0;
			}
			bChutesLook = true;
			bLookSet = false; // (a cut to them)
		}
		if (Shot.bClose && Shot.bAce && !S.bClose && RealT >= Due - 1.5)
		{
			// (an ace's lead still flying, the first ace's; with none, as in a battle with no ace and no test ace, no
			// pictures: the art director's two frames of his marks, close and from the chase view)
			int32 AceGroup = INDEX_NONE, AceKey = INDEX_NONE;
			for (const TPair<int32, int32>& Lead : AceLead)
			{
				for (const AirShow::PlaneOut& P : S.Show.Planes())
				{
					if (AceKey == INDEX_NONE && P.Key == Lead.Value && P.bShown && !P.bFalling && !P.bOnGround)
					{
						AceGroup = Lead.Key;
						AceKey = P.Key;
					}
				}
			}
			if (AceKey == INDEX_NONE)
			{
				Shot.bTaken = true;
				UE_LOG(LogTheater, Display, TEXT("Air battle: ace picture %s: no ace's aircraft flying, so none taken."), *Shot.Name);
				continue;
			}
			RideOn(AceGroup, AceKey);
			AceEyeKey = Shot.bChase ? INDEX_NONE : AceKey;
			CloseOffAt = -1.0;
			UE_LOG(LogTheater, Display, TEXT("Air battle: ace picture %s on key %d (group %d), %s."), *Shot.Name, AceKey, AceGroup,
				Shot.bChase ? TEXT("the chase view behind him") : TEXT("the eye 8 m off his marks"));
		}
		else if (Shot.bClose && !S.bClose && RealT >= Due - 1.5)
		{
			bRideOther = Shot.bOther;
			int Squadron = -1;
			if (Shot.bChase)
			{
				// (as he would take it: a double click on the tag of his first fighter squadron up, else his first,
				// then one step on along it, so the plate reads its second aircraft)
				for (const int Id : AirDesk::RideSquadrons(S.Words.Tags, S.Show.Planes()))
				{
					const AirDesk::Tag* Tag = S.TagOf(Id);
					if (Tag && Tag->bMine && (Squadron < 0 || (Tag->bFighter && !S.TagOf(Squadron)->bFighter)))
					{
						Squadron = Id;
					}
				}
			}
			const int Leader = Squadron >= 0 ? AirDesk::RideStep(S.Show.Planes(), Squadron, -1, 0) : -1;
			const int32 Marked = Shot.bMarks ? MostMarked() : INDEX_NONE;
			if (Marked != INDEX_NONE)
			{
				for (const AirShow::PlaneOut& P : S.Show.Planes())
				{
					if (P.Key == Marked)
					{
						RideOn(P.Group, P.Key);
						MarksEyeKey = P.Key;
						UE_LOG(LogTheater, Display, TEXT("Air battle: strike marks picture on %s (key %d): %d strikes on it, %d laid near the eye, %d kept in all."),
							*AirParts::Wide(P.Model), P.Key, PlaneMade.Contains(P.Key) ? PlaneMade[P.Key].Marks.Num() : 0, MarkDecals, MarkStrikes);
					}
				}
			}
			else if (Leader >= 0)
			{
				RideOn(Squadron, Leader);
				Press(TEXT("ride:next"));
			}
			else
			{
				Press(TEXT("ride"));
			}
		}
		if (Shot.bShips && ShipsLook < 0 && GunsLook < 0 && FirstSunk >= 0 && RealT >= Due - 2.0)
		{
			if (S.bClose)
			{
				Press(TEXT("ride"));
				CloseOffAt = -1.0; // (the ride is off: its old time must not take the next ride off a tick after it begins)
			}
			ShipsLook = FirstSunk;
		}
		if (Shot.bGuns && GunsLook < 0 && ShipsLook < 0 && GunsShip >= 0 && RealT >= Due - 2.0)
		{
			if (S.bClose)
			{
				Press(TEXT("ride"));
				CloseOffAt = -1.0;
			}
			GunsLook = GunsShip;
		}
		if (RealT >= Due)
		{
			Shot.bTaken = true;
			FScreenshotRequest::RequestScreenshot(FPaths::Combine(ShotFolder, AirParts::Wide(S.Recording.Key) + TEXT("-") + Shot.Name + TEXT(".png")), true, false);
			if (FilmCritic::On()) { FilmCritic::Still(Shot.Name); } // film critic: the still's camera (and a strip after it)
			++ShotsTaken;
			if (!Shot.bClose && !Shot.bShips && !Shot.bGuns && !Shot.bChutes)
			{
				StrategyShotLog(Shot.Name);
			}
			if (Shot.bClose)
			{
				CloseOffAt = RealT + RideHold;
			}
			if (Shot.bShips)
			{
				ShipsLookOffAt = RealT + 0.5;
			}
			if (Shot.bGuns)
			{
				GunsLookOffAt = RealT + 0.5;
			}
			if (Shot.bChutes)
			{
				ChutesLookOffAt = RealT + 0.5;
				int32 Hung = 0;
				for (const AirShow::Thing& T : S.Show.Things())
				{
					if (T.Kind == AirShow::ThingKind::Chute && T.bOpen && T.Man.Down < 0.0 && FVector::Dist(World(T.At.X, T.At.Y, T.At.Z), ChutesWorld) < 1500.0 * UnitsPerMetre)
					{
						++Hung;
					}
				}
				const APlayerCameraManager* Cam = GetWorld() && GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->PlayerCameraManager : nullptr;
				UE_LOG(LogTheater, Display, TEXT("Air battle: parachutes picture: %d open canopies within 1.5 km of the look, the eye %.0f m from their middle."),
					Hung, Cam ? FVector::Dist(Cam->GetCameraLocation(), ChutesWorld) / UnitsPerMetre : -1.0);
			}
		}
	}
	if (ChutesLookOffAt >= 0.0 && RealT >= ChutesLookOffAt)
	{
		ChutesLookOffAt = -1.0;
		bChutesLook = false;
		bLookSet = false; // (a cut back to the fight)
	}
	if (GunsLookOffAt >= 0.0 && RealT >= GunsLookOffAt)
	{
		GunsLookOffAt = -1.0;
		GunsLook = -1;
		GunsEyeFor = -1;
		bLookSet = false; // (a cut back to the fight)
	}
	if (ShipsLookOffAt >= 0.0 && RealT >= ShipsLookOffAt)
	{
		ShipsLookOffAt = -1.0;
		ShipsLook = -1;
		ShipsEyeFor = -1;
		bLookSet = false; // (a cut back to the fight)
	}
	if (CloseOffAt >= 0.0 && RealT >= CloseOffAt)
	{
		CloseOffAt = -1.0;
		MarksEyeKey = INDEX_NONE;
		ScrewEyeKey = INDEX_NONE;
		AceEyeKey = INDEX_NONE;
		DiesEyeKey = INDEX_NONE;
		if (S.bClose)
		{
			Press(TEXT("ride"));
		}
	}
	// The after card, then quit (or once the battle has run long past the last picture).
	if (S.bCard && !bCardShot)
	{
		bCardShot = true;
		CardShotAt = RealT + 1.0;
	}
	if (bCardShot && CardShotAt >= 0.0 && RealT >= CardShotAt)
	{
		CardShotAt = -1.0;
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(ShotFolder, AirParts::Wide(S.Recording.Key) + TEXT("-08-after-card.png")), true, false);
		if (FilmCritic::On()) { FilmCritic::Still(TEXT("08-after-card")); } // film critic: the still's camera
		++ShotsTaken;
		QuitAt = RealT + 2.0;
	}
	if (RealT > 1500.0)
	{
		QuitAt = RealT + 1.0;
	}
}
