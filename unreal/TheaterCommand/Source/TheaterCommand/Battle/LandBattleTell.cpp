// A measurement's tool (tc.Speed.WarmTell, off as it comes: Campaign/TheaterSpeed.h): the kinds of mesh and paint
// the Mac draws for the first time after a land battle's opening, named in the log as they come.
//
// Why. The Mac makes a paint's shaders and pipelines the first time a mesh wearing it is drawn in a pass, and the
// frame waits. tc.Speed.WarmField has that work done as the field comes up for the paints the battle's own meshes
// wear by then (LandBattleWarm.cpp). On the Mac, 24 December 2026 (Vinnitsa, the engine's own frame recorder), it
// took the second of standing picture out of the fight's first moment; two short stalls stayed, at the film's first
// close cut (10 pipelines, 0.17 s) and at a later cut to a tank (8, 0.13 s), each with one paint drawn for the first
// time. Which paint, on what kind of mesh, the recorder does not say, and the engine's own account of pipelines made
// late (r.PSOPrecache.Validation) is not in the editor's binary the game is run from. So the game says what was
// drawn for the first time at that moment, and the night's reader (Tools/speed_night/pipes.py) sets its lines beside
// the stalls.
//
// How. The renderer stamps every primitive part with the world's second it last drew it, in the picture or at all
// (a shadow, a part past the picture's edge): the speed census reads the same stamps (TheaterSpeed.cpp). Each of
// the battle's first frames and then twice a second every shown part of the battle's world is looked at, and each
// paint it wears gives a kind: the part's class, the paint whose shaders draw it, its shadow and its custom depth,
// as the shelf tells its sheets apart. Through the opening (its first five seconds, and for as long as the shelf
// hangs) the kinds are only counted: there, drawn, in the picture. The shelf's own sheets and fallen copies are
// among them, so a kind the shelf stood for is drawn by then. From then on a kind drawn for the first time, or for
// the first time in the picture, has one line, with the part that wore it, the battle's second, and whether the
// kind was on the field through the opening (then drawing it once at the opening would do) or was made since (then
// the shelf wants a sheet for it by name). No more than LandTell::Most lines a battle. Nothing is made, moved or
// changed by it.
//
// What it cannot say: a model's nearer level drawn for the first time in a paint its farther levels do not wear
// (the kind is the part's, with every paint it has).
//
// At 2 it also takes one still while the shelf hangs (asked for from WarmField, the frame after the shelf's last
// step), into the run's own picture folder: the picture with every sheet round the eye, to be looked at for a speck.

#include "Battle/LandBattle.h"

#include "Battle/LandBattleState.h"
#include "Campaign/TheaterSpeed.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

/** (a name of its own, as LandWarm has: the build may join this file to another) */
namespace LandTell
{
	/** The opening lasts so long at least, seconds (and for as long as tc.Speed.WarmField's shelf hangs). */
	constexpr double Opening = 5.0;
	/** Every one of the battle's first frames is looked through, as far as this one; after it, a look so often, seconds. */
	constexpr int32 EachFrame = 12;
	constexpr double Every = 0.5;
	/** No more lines than this a battle. */
	constexpr int32 Most = 80;
	/** A part's places for paints looked at at most; on a procedural mesh two empty ones in a row end the look (it
	 * says nothing of how many it has: LandBattleWarm.cpp, WarmLook). */
	constexpr int32 Places = 24;

	/** The paint a mesh is drawn by: a dynamic instance draws by its parent's shaders (as LandWarm::PaintOf). */
	static const UMaterialInterface* PaintOf(const UMaterialInterface* Ink)
	{
		while (const UMaterialInstanceDynamic* Own = Cast<const UMaterialInstanceDynamic>(Ink))
		{
			Ink = Own->Parent.Get();
		}
		return Ink;
	}
}

void ALandBattle::BeginWarmTell()
{
	WarmTelling = -1;
	WarmTellFrames = WarmTold = 0;
	WarmTellBegan = -1.0;
	WarmTellNext = WarmTellSince = 0.0;
	bWarmTellOpening = true;
	bWarmStillTaken = false;
	WarmThere.Reset();
	WarmDrawn.Reset();
	WarmSeen.Reset();
}

void ALandBattle::WarmTell()
{
	const UWorld* Field = GetWorld();
	if (WarmTelling < 0)
	{
		WarmTelling = TheaterSpeed::WarmTell();
		WarmTellBegan = FPlatformTime::Seconds();
		// (a second's room: a part drawn in the frame the battle opened in counts)
		WarmTellSince = Field ? Field->GetTimeSeconds() - 1.0 : 0.0;
	}
	if (WarmTelling <= 0 || !Field || !State.IsValid())
	{
		return;
	}
	++WarmTellFrames;
	const double Clock = FPlatformTime::Seconds();
	if (WarmTellFrames > LandTell::EachFrame && Clock < WarmTellNext)
	{
		return;
	}
	THEATER_SPEED_SCOPE(LandWarmTell);
	WarmTellNext = Clock + LandTell::Every;
	// (the opening ends once, after this look: with its seconds over and the shelf, if one hangs, taken down)
	const bool bShelfHangs = bWarmBegun && !bWarmDone;
	const bool bEnding = bWarmTellOpening && !bShelfHangs && Clock - WarmTellBegan >= LandTell::Opening;
	const double BattleNow = State->Battle;
	for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
	{
		UPrimitiveComponent* Part = *It;
		if (!Part || Part->GetWorld() != Field || !Part->IsRegistered() || !Part->IsVisible())
		{
			continue;
		}
		const bool bInPicture = static_cast<double>(Part->GetLastRenderTimeOnScreen()) >= WarmTellSince;
		const bool bAtAll = bInPicture || static_cast<double>(Part->GetLastRenderTime()) >= WarmTellSince;
		const bool bShade = Part->CastShadow != 0;
		const bool bDepth = Part->bRenderCustomDepth != 0;
		const uint32 Sort = HashCombine(PointerHash(Part->GetClass()), (bShade ? 1u : 0u) | (bDepth ? 2u : 0u));
		// (one paint of the part's, or none where it has none to read)
		auto Note = [&](const UMaterialInterface* Worn)
		{
			const uint64 Mark = (static_cast<uint64>(Sort) << 32) | static_cast<uint64>(PointerHash(Worn));
			if (bWarmTellOpening)
			{
				WarmThere.Add(Mark);
			}
			const bool bFirstAtAll = bAtAll && !WarmDrawn.Contains(Mark);
			const bool bFirstInPicture = bInPicture && !WarmSeen.Contains(Mark);
			if (bFirstAtAll)
			{
				WarmDrawn.Add(Mark);
			}
			if (bFirstInPicture)
			{
				WarmSeen.Add(Mark);
			}
			if (bWarmTellOpening || !(bFirstAtAll || bFirstInPicture) || WarmTold >= LandTell::Most)
			{
				return;
			}
			++WarmTold;
			const AActor* Holder = Part->GetOwner();
			UE_LOG(LogTheater, Display, TEXT("Land battle: first drawn at %.1f s of battle: %s.%s (%s) wears %s%s%s, %s; %s (%d of at most %d lines)"),
				BattleNow, Holder ? *Holder->GetClass()->GetName() : TEXT("-"), *Part->GetName(), *Part->GetClass()->GetName(),
				Worn ? *Worn->GetName() : TEXT("no paint to read"), bShade ? TEXT("") : TEXT(" (no shadow)"), bDepth ? TEXT(" (custom depth)") : TEXT(""),
				bFirstInPicture ? TEXT("in the picture") : TEXT("outside the picture (a shadow, or past its edge)"),
				WarmThere.Contains(Mark) ? TEXT("a kind on the field since the opening") : TEXT("a kind made since the opening"),
				WarmTold, LandTell::Most);
		};
		// (a procedural mesh says nothing of how many paints it has, so its places are tried as WarmLook tries them;
		// any other part is asked)
		const bool bProbe = Part->IsA<UProceduralMeshComponent>();
		const int32 Last = bProbe ? LandTell::Places : FMath::Min(Part->GetNumMaterials(), LandTell::Places);
		int32 Empty = 0, Paints = 0;
		for (int32 K = 0; K < Last && (!bProbe || Empty < 2); ++K)
		{
			if (const UMaterialInterface* Paint = LandTell::PaintOf(Part->GetMaterial(K)))
			{
				Empty = 0;
				++Paints;
				Note(Paint);
			}
			else
			{
				++Empty;
			}
		}
		if (Paints == 0)
		{
			Note(nullptr);
		}
	}
	if (bEnding)
	{
		bWarmTellOpening = false;
		UE_LOG(LogTheater, Display, TEXT("Land battle: as it opened, %d kinds of mesh and paint were on the field, %d of them drawn and %d in the picture (%d frames, %.1f s); from now on each kind the Mac draws for the first time is named as it comes, %d lines at most. (tc.Speed.WarmTell 0: none of this, as before)"),
			WarmThere.Num(), WarmDrawn.Num(), WarmSeen.Num(), WarmTellFrames, Clock - WarmTellBegan, LandTell::Most);
	}
}

void ALandBattle::WarmStill()
{
	if (bWarmStillTaken || WarmTelling < 2)
	{
		return;
	}
	bWarmStillTaken = true;
	// (into the run's own picture folder, -TheaterLandBattleShots or -TheaterShots, else Saved/LandEyes: as a placed eye's stills)
	FString Folder = ShotFolder;
	if (Folder.IsEmpty() && !FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), Folder))
	{
		Folder = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("LandEyes"));
	}
	IFileManager::Get().MakeDirectory(*Folder, true);
	const FString File = FPaths::Combine(Folder, FString::Printf(TEXT("%s-warm-shelf.png"), *Key));
	FScreenshotRequest::RequestScreenshot(File, true, false);
	UE_LOG(LogTheater, Display, TEXT("Land battle: a still of the picture while the opening's shelf hangs (%d sheets and %d fallen copies round the eye, its frame %d): %s (tc.Speed.WarmTell 2)"),
		WarmSheets.Num(), WarmCopies.Num(), WarmFrames, *File);
}
