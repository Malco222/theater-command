#pragma once

#include "CoreMinimal.h"
#include "Effects/BattleEffects.h"
#include "Battle/ConvoyLooks.h" // D1 hook (convoy looks)
#include "Battle/FleetSea.h" // (the real water, row "realsea")
#include "Battle/HullSeaScene.h" // (the sea against the ships, row "hullsea")
#include "Battle/SeaFoam.h" // (the ships' foam on the stage's sea, row "seafoam")
#include "Battle/SeaFoamMesh.h" // (its mesh, and the lean way to it: tc.Speed.LeanFoam)
#include "Battle/SeaOil.h" // (oil on the stage's sea, row "seaoil")
#include "Battle/SeaUnder.h" // U1 hook (under water)
#include "Battle/SeaWeather.h" // the clouds and the weather (step 13)
#include "Battle/SeaFrames.h" // (the release 2 ocean, step 0: the frames by thread)
#include "Battle/SeaLookSwitches.h" // (the release 2 ocean, step 0: the sea's look in force)
#include "Battle/SeaMarksPool.h" // (the release 2 ocean, step 1(a): DrawMarks' meshes kept)
#include "Battle/SeaReel.h" // (the ship detail plan, R1.1: the BEFORE reel's measured shots)
#include "Battle/FreeEye.h" // (the sea free eye: the camera thread's free camera core)
#include "Battle/SeaFreeEyeGlue.h" // (the sea free eye: the sea's side of it, -TheaterSeaFreeEye=)
#include "Battle/HeavyWeather.h" // S6 hook (heavy weather: bow spray and ship ice)
#include "Battle/SeaNight.h" // (the release 2 ocean, step 11: night fighting's looks, -TheaterSeaNightFight=)
#include "Battle/SeaDayCore.h" // (the release 2 ocean, step 11: the battle's light from its field, -TheaterSeaDay=field)
#include "Battle/SeaNightDome.h" // (the release 2 ocean, step 11(f): the moon and the stars, with the field's day)
#include "Battle/SeaFeed.h" // (the live battle's views)
#include "GameFramework/Actor.h"
#include "SeaBattle.generated.h"

class AAirStage;
class ACameraActor;
class ACampaignEnvironment;
class FCampaignSession;
class FJsonObject;
class UAudioComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class USceneComponent;
class USkyLightComponent;
class USoundAttenuation;
class USoundBase;
class UStaticMesh;
class UTexture2D;
class SSeaBattleScreen;
class SWidget;
struct FSeaBattleState;
struct FSeaLivePart;
struct FConvoyDeskHost;
namespace SeaAdmiral { class Desk; }
namespace DeepSound { struct Choice; }
namespace SeaGrand { class Body; }
namespace SeaAboard { class Men; }
namespace SeaDirector { struct Doom; }
namespace SeaLiveEye { struct Shot; }

/** The sea battle camera's kinds of shot (ASeaBattle::ShotEye). */
enum class ESeaShot : uint8 { Fleets, Line, Broadside, Rangefinder, Hit, Tracks, Strike, Sinking, Overview, Burning, Funnels, Water, BothLines, Under /* U1 hook (under water) */ };

/**
 * The fleet action's 3D scene (the ship behaviour plan's B0: the sea battle had no scene, so its ships' seamanship could
 * not be seen). The battle itself is the rules' (src/battle/sea): this scene hands its views to the playback core
 * (SeaShow), which steams every ship of every piece, and draws what the core says: the ships under way on the open sea
 * (the Pearl Harbor stage's sea, ships, hit looks and ends: AAirStage raised as the open sea, each ship steered), their
 * wakes and bow waves, the salvos, the columns of water round the target, the hits, the fires, the ships going down and
 * their oil burning, the torpedo tracks, the carriers' strikes and the flak, and the sound.
 *
 * One feed for now: a recorded action (Content/Data/SeaBattles/<key>.json, written by tools/sea-record on the rules
 * branch), "-TheaterSeaBattle=<key>" on the command line (two-lines, light-ships, samar), played as it was fought, the
 * camera cutting between the moments the action holds (the fleets before contact, the battle line steaming in line ahead
 * once it forms, a battleship's broadside, the fall of shot
 * through a rangefinder's long lens, a hit, the torpedo tracks, a strike diving, a ship going down, the whole battle from
 * above, its end). With "-TheaterSeaBattleShots=<folder>" it takes those as the art director's pictures, skipping the
 * quiet stretches between them, and quits.
 *
 * The other feed is the live battle, his to command (the row "seacommand", Battle/SEA-LIVE.md; SeaBattleLive.cpp): the
 * rules' own battle, opened by BeginLiveCall, asked for its next second as the picture needs it (Battle/SeaLive), under the
 * admiral's desk (Battle/SeaAdmiral, SSeaAdmiralScreen) and a camera of his own (Battle/SeaLiveEye); handed back at its end.
 *
 * Over it the screen (SSeaBattleScreen): for now the tug-of-war bar alone at the top, each side's flag at its end and
 * the knot sliding toward the side that is losing (SeaFeed::KnotOf on the view the picture has reached, eased here);
 * and, behind the naval rules' "Friendly torpedoes" switch, the torpedo words (Battle/SeaWordsCore: GetTorpedoWords).
 *
 * The world: X up the board (the board's north), Y across it (the board's east), Z up from the sea, 100 units a metre;
 * the actor stands at the origin, unturned, as the stage does. A heading clockwise from north is Unreal's yaw.
 *
 * Other flags: "-TheaterSeaBattleSpeed=2" (the battle's pace, 0.25 to 4), "-TheaterSeaBattleFrom=300" (start there),
 * "-TheaterSeaHour=9.5" (the hour of the day, for the sun), "-TheaterSeaWake=1,1" (the wakes' brightness and strength),
 * "-TheaterSeaNoFunnels" (no funnel smoke; there is none either on an effects kit without its own "funnel" kind),
 * "-TheaterSeaShowAll" (every boat drawn: else an enemy boat is drawn only once the player's ships have found her),
 * "-TheaterSeaTextScale=1.25" (the screen's size over Unreal's own, 0.75 to 2, as the air screen's).
 */
UCLASS()
class THEATERCOMMAND_API ASeaBattle : public AActor
{
	GENERATED_BODY()

public:
	ASeaBattle();

	/** "-TheaterSeaBattle=<key>" on the command line. */
	static bool WantsReplay(FString& OutKey);
	/** Plays a recorded action two seconds in, once the table and the room's light are up (so that they are put away after). */
	void ReplayWhenReady(const FString& InKey);
	/** Plays a recorded action now. False, with a warning, if the file is missing or unreadable. */
	bool BeginReplay(const FString& InKey);
	/**
	 * (D1, ruling 241) The month's submarine scene inside the campaign: a staged recording's text (TC.subScene's
	 * `recording`), played through its windows (field.staged.beats, each at (to - from) / screen, cut between), its
	 * caption (the recording's after lines) over the last window and a few seconds after, then closed, the table given
	 * back. A key or a click skips it at any moment. The picture run's and the test's flags are not read. False, with a
	 * warning, where the text does not read (nothing taken from the screen then).
	 */
	bool BeginMonthScene(const FString& Text, const FString& Name);
	/** How high the water stands at a place of the board (metres over the still sea; X east, Y north), as drawn this frame:
	 * the real water's waves, bow waves and wakes (row "realsea", Battle/FleetSea.h). 0 with the flat sea, and while the eye
	 * is under the water. Some three tenths of a microsecond a call. */
	double SeaUpAt(double BoardX, double BoardY) const;
	/** The month's scene is playing (BeginMonthScene). */
	bool IsMonthScene() const { return bMonthScene; }
	/** The month's scene's caption as the screen shows it now: its lines, and how far it has come up (0 to 1); false
	 * while none is shown. */
	bool GetCaption(TArray<FString>& OutLines, float& OutShown) const;
	/** The row "seacommand" (Command your own sea battles), or -TheaterSeaCommand=1: the command line read afresh each time. */
	static bool CommandOn();
	/** A battle he commands (Battle/SEA-LIVE.md), opened by the rules' own call: Function customSeaStart or seaStart,
	 * ArgumentsJson its JSON array. False: nothing is on the screen, and the door takes the actor away. */
	bool BeginLiveCall(FCampaignSession* InSession, const FString& Function, const FString& ArgumentsJson);
	/** Run once, as the live battle closes, with no call on the rules still running: TC.battleEnd's answer, empty where the
	 * rules failed (the action is the staff's then). */
	TFunction<void(const FString& EndJson)> HandBack;
	/** "-TheaterSeaLive=<file>": a battle of his own from the command line (the file: customSeaStart's spec), for the Mac's
	 * check; "-TheaterSeaLiveDrive=<file>" plays it by itself (Battle/SeaLiveDrive.h). */
	static bool WantsLive(FString& OutSpec);
	void LiveWhenReady(const FString& Spec);
	/** The live battle's desk (null in any other), and the flags on its card: 0 his, 1 the enemy's (SSeaAdmiralScreen). */
	SeaAdmiral::Desk* Admiral();
	UTexture2D* AdmiralFlag(int32 Which);
	/** The month's scene skipped (a key or a click on its screen): it closes on the next frame. */
	void SkipMonthScene() { bMonthEnding = bMonthScene; }
	/** U1 hook (under water): the month scene's U and Shift+U, handed over by its screen (which takes every key there). */
	void UnderKey(bool bShift);
	/** The sea free eye (Battle/SEA-FREE-EYE.md): on in this battle (-TheaterSeaFreeEye=1 in a full battle watched live),
	 * and the screen's hands handed over: a key by its plain name, the screen's FKey turned, with Control, Command or
	 * Option held (bChord) (true: Handled, by the glue's SeaFreeEye::ScreenKey: a release only for a key whose press the
	 * screen took; U gives the free camera back first, then goes to UnderKey as today), the wheel's notches, a trackpad's
	 * slide (picture widths and heights), pinch and twist (degrees), a click or a double click at a point of the picture
	 * (its share of the width and the height, 0..1 from the top left), and every held key let go (the screen lost the
	 * keys). */
	bool HasFreeEye() const { return bFreeEye; }
	bool FreeKey(SeaFreeEye::KeyName Key, bool bDown, bool bShift, bool bRepeat, bool bChord);
	void FreeWheel(float Notches);
	void FreeGesture(double SlideRight, double SlideAhead, double Pinch, double Twist);
	void FreeClick(const FVector2D& Share, bool bDouble);
	void FreeLetGoKeys();

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** The tug-of-war bar for the screen (SSeaBattleScreen): the knot from the player's flag, 0 to 1, eased (0.5 level,
	 * past the middle he is winning), and each side's flag; false while the recording gives no lost shares for it. */
	bool GetBar(double& OutKnot, UTexture2D*& OutMine, UTexture2D*& OutTheirs) const;

	/** One tag of the torpedo words (Battle/SeaWordsCore): where its foot stands, over the top of its piece's leading ship (a
	 * share of the screen across and down, 0 to 1), and its words; how far in front of the eye that ship lies (world
	 * units along the eye's look), its piece, and whether that piece is the camera's subject (the screen stands the
	 * subject's tag first, then the nearest: SeaWords::Lay). */
	struct FTorpedoTag
	{
		FVector2D At = FVector2D::ZeroVector;
		FString Text;
		double Deep = 0.0;
		int32 Piece = INDEX_NONE;
		bool bSubject = false;
	};
	/** The torpedo words for the screen (the naval rules behind their "Friendly torpedoes" switch): a tag over each of the
	 * player's own pieces holding its salvo or turning clear of one, where it is on the screen in front of the eye, and the
	 * line of the camera's subject piece (empty while that piece has none); false while there are neither. */
	bool GetTorpedoWords(TArray<FTorpedoTag>& OutTags, FString& OutLine) const;

private:
	/** One of the camera's moments (the picture run's pictures; the shots it cuts between when watched). */
	struct FShot
	{
		FString Name;
		ESeaShot Kind = ESeaShot::Overview;
		double At = 0.0;         // battle seconds
		int32 Subject = -1;      // a ship's key (the show's), or -1
		int32 Other = -1;        // the ship she fires on (Broadside), her piece (Fleets), the side (Line), 1 for a salvo
		                         // from a boat the player has not found (Tracks: a lookout's view), or -1
		FVector2D Spot = FVector2D::ZeroVector; // board metres: where it happens (a splash, a track's start, an oil fire)
		FVector2D Way = FVector2D::ZeroVector;  // a track's way; a ridden shot's (BothLines) speed, board metres a second;
		                                        // the Broadside's, not a way: the end and the side of her its camera took
		/** A shot PlanShots weighed whole (BothLines): the eye and the point it looks at as it cuts in (board metres, Z up),
		 * the lens, and how long it holds (seconds from the cut) before the camera goes up to the whole battle. */
		FVector EyeFrom = FVector::ZeroVector, LookAt = FVector::ZeroVector;
		double Lens = 0.0, Hold = 0.0;
		bool bTaken = false;
	};
	/** A torpedo's track on the sea: from where it was fired to its head, and when it stopped (battle seconds, -1 running);
	 * an oxygen torpedo's (the Japanese ships' Type 93) leaves a third of the bubbles. */
	struct FTrackLine
	{
		FVector2D From = FVector2D::ZeroVector, Head = FVector2D::ZeroVector;
		double StopT = -1.0;
		bool bOxygen = false;
	};
	/** A ship's wake: her stern's path (board metres), each point's battle time, how much wake she made there (Strength,
	 * her speed over her flank speed), her speed (m/s), beam and length then, and how far along her path it lies (S,
	 * metres from where the scene began drawing her: the foam's pattern rides on the water by it). */
	struct FWakePoint
	{
		FVector2D P = FVector2D::ZeroVector;
		double T = 0.0, Strength = 0.0, Beam = 20.0, Long = 100.0, Speed = 0.0, S = 0.0;
	};
	/** A ship broken in two as she goes: where (board metres, the sea over her cut), when, and her size. */
	struct FBreakUp
	{
		FVector2D At = FVector2D::ZeroVector;
		double T = 0.0, Heading = 0.0, Long = 100.0, Beam = 12.0, NextSteam = 0.0;
		int32 Puffs = 0;
		bool bSmoke = false, bOpen = false, bShut = false; // (black smoke from the cut; or, torn in two by her magazine, out of her longer part, until that is under)
	};
	/** A sound held back (flash before bang), on the real clock. */
	struct FLater
	{
		double At = 0.0;
		FName Name;
		FVector Where = FVector::ZeroVector;
		FName Family;
		float Volume = 1.0f;
		double BigWithin = 0.0; // (row "deepsound": a big moment when it is heard this near, metres; 0: none)
	};
	/** An oil fire lit while the picture run skipped ahead: lit once it lands, as long burning as it should be. */
	struct FOilLater
	{
		int32 Id = 0;
		FVector2D At = FVector2D::ZeroVector;
		double Reach = 0.0, Until = 0.0, Since = 0.0, LitAt = 0.0;
		FString Kind;
	};
	/** A flak burst due (the show gives each a delay). */
	struct FFlakLater
	{
		double At = 0.0;
		FVector Where = FVector::ZeroVector;
		FString Kind;
	};

	TSharedPtr<FSeaBattleState> State;
	TUniquePtr<FBattleEffects> Effects;
	TUniquePtr<FConvoyLooks> SubLooks; // D1 hook (convoy looks)
	TUniquePtr<FHeavyWeather> Weather;  // S6 hook (heavy weather): the bow spray, made only under -TheaterSeaSpray=1
	TUniquePtr<FSeaUnder> Under;       // U1 hook (under water)
	TUniquePtr<FSeaWeather> SkyWeather; // the clouds and the weather (the release 2 ocean plan, step 13)
	int32 UnderWindow = INDEX_NONE;    // U1 hook (under water): the window AimEye stands in (FSeaUnder::ByHandWindow his own dive)
	FSeaNight Night;                   // (the release 2 ocean, step 11: the searchlights and the fleet's star shells; off, it draws nothing)

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;
	UPROPERTY()
	TObjectPtr<AAirStage> Stage;
	UPROPERTY()
	TObjectPtr<ACameraActor> Eye;
	/** The wakes, bow waves and torpedo tracks: the foam on the campaign map's wake ink (M_Wake: its noise breaks the
	 * foam up), or on their own (M_SeaFoam, bTornFoam), laid afresh each frame; the marks that darken (oil on the water) on
	 * M_Highlight, which also takes the foam where the build has no M_Wake. */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Marks;
	UPROPERTY()
	TObjectPtr<USeaFoamMesh> Foam;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MarkInk;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> FoamInk;
	/** The picture that tears the foam and the oil (FleetSwell::MakeLace), made once, under bTornFoam or bSeaOil. */
	UPROPERTY()
	TObjectPtr<UTexture2D> FoamLace;
	/** Ships' oil on the water (M_SeaOil, bSeaOil), under the foam and the smoke. */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> OilSheet;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> OilInk;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PlaneInk;
	/** Where ships went down (DrawWrecks): their rafts, boats and wreckage and their men in the water, solid and lit on
	 * the pieces' material; near the eye laid every frame, throwing shadows, the rest twice a second. */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> WreckNear;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> WreckFar;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> WreckInk;
	/** One mesh an aircraft of the strikes, by the show's key. */
	UPROPERTY()
	TMap<int32, TObjectPtr<UProceduralMeshComponent>> Planes;
	UPROPERTY()
	TMap<FName, TObjectPtr<USoundBase>> Sounds;
	UPROPERTY()
	TMap<FName, TObjectPtr<USoundAttenuation>> Families;
	UPROPERTY()
	TObjectPtr<UAudioComponent> DayBed;
	UPROPERTY()
	TObjectPtr<UAudioComponent> BattleBed;
	/** (Row "deepsound".) Another fight's guns beyond this one, and the loops of the ships that burn, by the ship's key. */
	UPROPERTY()
	TObjectPtr<UAudioComponent> FarBed;
	UPROPERTY()
	TMap<int32, TObjectPtr<UAudioComponent>> FireLoops;
	/** The two flags at the bar's ends, the player's and the enemy's (Campaign/CampaignFlags, the card's own). */
	UPROPERTY()
	TObjectPtr<UTexture2D> MyFlag;
	UPROPERTY()
	TObjectPtr<UTexture2D> TheirFlag;

	/** The screen over the scene (the bar), and what holds it on the viewport a size larger (ShowScreen). */
	TSharedPtr<SSeaBattleScreen> Screen;
	TSharedPtr<SWidget> ScreenFrame;
	/** The bar's knot as drawn (eased toward the view's: MoveKnot), and whether the recording gives one at all. */
	double BarKnot = 0.5;
	bool bBarGiven = false;
	/** The torpedo words as placed this frame (PlaceTorpedoWords, once the eye is aimed), and the ship the eye is on (its
	 * shot's subject while that shot's own eye is used, AimEye; -1 none). */
	TArray<FTorpedoTag> TorpedoTags;
	FString TorpedoLine;
	int32 EyeSubject = -1;

	FString PendingReplay;
	FString RecordKey;
	double UnitsPerMetre = 100.0;
	double RealT = 0.0;
	double Speed = 1.0;
	bool bBegun = false;

	// The ships laid on the stage, by the show's key; the falls the kit is shedding debris for; the trails running
	// (fires on ships under way, funnel smoke), by the trail's id; the ships chosen to smoke from their funnels (2 a
	// plume a funnel, 1 one plume) and when they were chosen.
	TSet<int32> Laid;
	TMap<int32, double> DrawnLong; // (her model's length as the stage fitted it, metres: her stern for the wake)
	TMap<int32, double> DrawnRake; // (how far behind the tip of her deck her model's stem meets the water, metres: where her bow wave begins)
	TMap<int32, FVector> Falling;
	TSet<int32> FireTrails, FunnelTrails;
	/** The filmed fires of ships that began to sink, by trail: since when (seconds) each dies out on her. */
	TMap<int32, double> FiresDying;
	TMap<int32, uint8> FunnelsChosen;
	double FunnelsChosenAt = -100.0;
	int32 FunnelsShot = -2; // (the shot the funnels were chosen for: chosen again at once on a cut)
	double FunnelsFedAt = -100.0; // (when their smoke was last laid: a leap of the clock leaves a hole in it)
	// The ships broken in two, by the show's key, and the trails pouring smoke from their breaks.
	TMap<int32, FBreakUp> Breaks;
	TSet<int32> BreakTrails;
	bool bFunnels = false;
	// (while the scene lays its own oil fires: the kit's ground is the sea there, not the deck of a ship over it)
	bool bOnWater = false;
	TMap<int32, TArray<FWakePoint>> Wakes;
	TMap<int32, FTrackLine> Tracks;
	// The wrecks as drawn: each wreck's navy (the kit's rows) and the merchant ships among them; how black with oil each
	// man in the water is (0 to 1); the floats and men in the far mesh as last laid, and when; the battle time last drawn;
	// the most points laid in a frame.
	TMap<int32, FString> WreckNavy;
	TSet<int32> WreckMerchants;
	TMap<int32, float> OilOnMen;
	TSet<int32> FarFloats, FarMen;
	// (the men going over the side now, and when each landed in the water: his splash, DrawMarks)
	TSet<int32> MenJumping;
	TMap<int32, double> MenLanded;
	double WrecksFarAt = -100.0, WrecksDrawnAt = 0.0;
	int32 WrecksMostDrawn = 0;
	/** The near wreck mesh's shape as last made: its points' count, then its triangles (DrawWrecks sends only the points
	 * again while it holds). */
	TArray<int32> WreckNearShape;
	/**
	 * The men in the water drawn as the sailor files' men (Battle/SeaSailors, DrawWrecks): the nearest few skinned afresh
	 * every frame, each a mesh of his own put where he is (SailorLive, and whom each shows and what its triangles and
	 * colours were made for); the rest as copies of a pose bank's meshes, one a file, dress, act, pose, level and hand,
	 * made as first needed (SailorCopies by SailorCopyOf's key, -2 where it cannot be made), each man's copy and slot, the
	 * slots put away to be used again, and the copies moved this frame.
	 */
	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> SailorLive;
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> SailorCopies;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> SailorMeshes;
	struct FLiveSailor
	{
		int32 Man = 0;
		int64 Made = -1;
	};
	TArray<FLiveSailor> SailorLiveOf;
	struct FBankedSailor
	{
		int32 Copy = -1, Slot = -1;
		FVector At = FVector::ZeroVector;
		double Yaw = 0.0;
		bool bSeen = false;
	};
	TMap<int32, FBankedSailor> SailorBanked;
	TMap<int64, int32> SailorCopyOf;
	TArray<TArray<int32>> SailorFree;
	TArray<uint8> SailorDirty;
	TMap<FString, int32> ShapeOf; // a model's name to its shape's place in Shapes
	struct FPlaneShape
	{
		TArray<FVector> Points;
		TArray<int32> Triangles;
		TArray<FVector> Normals;
		TArray<FColor> Colors;
	};
	TArray<FPlaneShape> Shapes;
	double WakeBright = 0.85, WakeStrength = 1.0;

	// The camera.
	TArray<FShot> Shots;
	int32 ShotNow = -1;
	FVector EyeAt = FVector::ZeroVector;
	FRotator EyeFacing = FRotator::ZeroRotator;
	double EyeLens = 50.0;
	/** A cut is told to the renderer (so the last shot's smoke, wakes and light are not carried a frame into the new one):
	 * owed on the first picture and after a skip; and the ticks since the last one, so that a picture waits for its
	 * shot to settle. */
	bool bEyeCut = true;
	int32 TicksSinceCut = 0;
	/** The sea free eye (Battle/SEA-FREE-EYE.md), off unless -TheaterSeaFreeEye=1 in a full battle watched live: the core
	 * (its Set the sea's, SeaFreeEye::SeaSettings), the glue's state (his hands, the pick, the lock, the division ids, the
	 * drive, the lens's ease), the floor (the drawn sea, never under its still face), the frame's real seconds unclamped,
	 * the real clock, the ceiling under this battle's sky, the player's side, whether it owns the camera this frame (set in
	 * AimEye), the ship it follows, and the refreshes it drives while it owns the camera (the funnels and the far wrecks). */
	FreeEye::Eye Free;
	SeaFreeEye::State FreeState;
	SeaFreeEye::SeaFloor FreeFloor;
	bool bFreeEye = false, bFreeRide = false, bFreeNow = false;
	double FreeDt = 0.0, FreeRealNow = 0.0, FreeCeiling = SeaFreeEye::EyeMost;
	int32 FreeSide = 0, FreeHero = -1;
	SeaFreeEye::Refresh FunnelsFree, WrecksFree;
	/** The director's eye of the last frame (centimetres, the world's axes), whoever had the camera: a U that gives the free
	 * camera back dives from it (UnderKey), never from where the free eye was flown (Q9). */
	FVector FreeDirAt = FVector::ZeroVector;
	/** The free eye's frame, from AimEye: the director's From, To and Lens in (centimetres, the world's axes, horizontal
	 * degrees); the free eye's out when it owns the camera (bOutFree), with its own cut (bOutCut). */
	void FreeAim(bool bHandDive, FVector& From, FVector& To, double& Lens, bool& bOutFree, bool& bOutCut);
	/** Where each ship last stood (board metres) and her heading, for a shot on a ship the show no longer draws. */
	TMap<int32, FVector4> LastSeen;

	// The picture run.
	FString ShotFolder;
	int32 NextPicture = 0;
	double PictureAt = -1.0;
	double QuitAt = -1.0;
	bool bSkipping = false;
	int32 PicturesTaken = 0;
	/** How long each frame took (seconds), the battle's own from its second second on (not a picture run's skips, nor a
	 * picture's own frame: those counted apart), for the frame-time line at the end (SayFrameTimes); whether the last
	 * frame was one of those; and whether the line is said. */
	TArray<float> FrameTimes;
	/** (the real clock at the last tick, FPlatformTime: the engine holds a tick's DeltaSeconds to 0.4 s at the most,
	 * so a stall would read short; the pre-check, 22 November) */
	double LastTickClock = -1.0;
	int32 FramesLeftOut = 0;
	bool bLastFrameApart = false;
	bool bFrameTimesSaid = false;
	/** (the release 2 ocean plan, step 0: measure first) The same frames by thread, the game's, the renderer's, the RHI's
	 * and the graphics chip's, with the whole frame and the effects kit's ground asks in each (GroundAsks, counted in its
	 * ground), from ThreadsFrom seconds of play, for the threads' line and the "Sea look:" line after the frame-time line
	 * (SayThreadsAndLook). "-TheaterSeaBench=drop,span" (Tools/sea_bench.sh) counts them from its drop and quits span
	 * seconds later (BenchUntil), or at the battle's end ("drop,end": there). SeaLook: the sea's look as OpenOn applied
	 * it, which the "Sea look:" line says. */
	SeaFrames::Record Threads;
	int32 GroundAsks = 0;
	double ThreadsFrom = 1.0;
	double BenchUntil = -1.0;
	SeaLookSwitches::Look SeaLook;
	/** (the release 2 ocean plan, step 1(a), pay first) -TheaterSeaMarksPool=1: DrawMarks' two meshes each made afresh only
	 * when its shape changes, its points sent again in place while the same points and triangles hold, and cleared once when
	 * it has nothing (Battle/SeaMarksPool.h: each one's shape as last made); by default, until the Mac's A/B, today's: both
	 * meshes made afresh every frame. */
	bool bMarksPool = false;
	/** The sea's dramatic splashes (Battle/SeaSplashRows.h), as the scene took them at its opening, both off by default: the
	 * naval columns by calibre (-TheaterSeaSplashes=1) and a torpedo's own column (-TheaterSeaTorpedoColumn=1). */
	bool bSplashRows = false, bTorpedoColumn = false;
	/** Whether the shells of battleships and heavy cruisers throw up water of their ship's own colour (Battle/SeaDye.h,
	 * -TheaterSeaDye=1, only with bSplashRows). */
	bool bShellDye = false;
	/** The ships' anti-aircraft tracers as thin streaks (-TheaterSeaTracers=1: battle-fx-sea-tracers.json over the kit's
	 * recipe), and each ship her nation's flag, moving in the wind (-TheaterSeaFlags=1: Battle/SeaFlags.h, drawn by the
	 * stage); both off by default, as the scene took them at its opening. */
	bool bThinTracers = false, bShipFlags = false;
	/** The burning oil and the burning ships as moving pictures of a simulated oil fire (-TheaterSeaFire=1: the effects kit's
	 * SetFilm). Off: the orange cones and the soft smoke, as before. */
	bool bFilmedFires = false;
	/** And the ships' funnel smoke as pieces of the same rolling smoke (-TheaterSeaFunnelFilm=1, only with them: the kit's
	 * SetFilmFunnels; row "seafunnels"). Off: soft round puffs. */
	bool bFilmedFunnels = false;
	/** And the columns of water that shells, bombs and torpedoes throw up (-TheaterSeaSplashFilm=1, only with the fires: the
	 * kit's SetFilm). Off: the naval rows' columns, piece by piece. */
	bool bFilmedColumns = false;
	/** And what those columns fling out on every side (-TheaterSeaFling=1, only with them: the kit's SetFilm reads the same word),
	 * which comes down on a ship close by (FHeavyWeather::Deluge). Off: a miss is one straight column. */
	bool bFlungWater = false;
	/** And what a hit on a ship shows (-TheaterSeaStruck=1, only with the fires: battle-fx-sea-struck.json over the kit's recipe):
	 * a ball of fire as big as the shell that turns into its own black smoke, left astern of her; and a ship lost to fire burns
	 * from where she was struck to both ends of her, and takes that fire with her (AAirStage::SetWholeFires). Off: a tank
	 * shell's sparks and five fires on her deck, as before. */
	bool bStruck = false;
	/** And, with it, a magazine that goes up: the great blast, a cloud that stands for a minute and her hull torn in two
	 * (-TheaterSeaMagazine=1: battle-fx-sea-magazine.json). Off: three bursts, and she goes down whole. */
	bool bMagazine = false;
	/** And how she takes it (25 December): a blow rolls, pitches and shakes the ship it strikes, by its weight and hers
	 * (-TheaterSeaRock=1: AAirStage::SetRocking, Battle/ShipRock.h), and tears wreckage off her that flies, falls round her and
	 * splashes (-TheaterSeaWreckage=1: battle-fx-sea-shipbits.json over the kit's recipe). Off: at the blow she lies still. */
	bool bRock = false, bWreckage = false;
	/** The battle filmed grand (-TheaterSeaGrand=1; Battle/SEA-GRAND.md): the film camera's great shots (SeaDirector), a low sun
	 * more often than not, and a camera that a broadside or a near shell shakes when its sound arrives. GrandBody stands only
	 * with it. GrandFelt: how much of the shaking the picture takes (1 in the film, less in his own view); GrandRoll: the
	 * picture turned over to the right, degrees, by a camera made fast to a rolling ship. Off: as before, all of it. */
	TSharedPtr<SeaGrand::Body> GrandBody;
	double GrandFelt = 1.0, GrandRoll = 0.0, GrandKey = 1.0, GrandFill = 1.0;
	int32 GrandKept = 0; // (SeaShow::ColumnRoom::Kept)
	double GrandKeptWithin = 900.0; // (and its KeptWithin)
	/** And filmed among her men (-TheaterSeaAboard=1, only with GrandBody and bDeckCrew; Battle/SeaAboard.h): beside a light gun's
	 * crew while it fires, and off the rail of a ship going down as they go over it. What the film camera asks of the ships as
	 * they are drawn. Null: no such shots. */
	TSharedPtr<SeaAboard::Men> FilmMen;
	void BoardShips();
	/** And a ship filmed until the sea has closed over her, a magazine seen whole, and the long glasses (-TheaterSeaEpic=1, only
	 * with GrandBody; Battle/SEA-GRAND.md, "To her very end"): how each ship goes down as the stage lays her. Null: none of
	 * those shots. */
	TSharedPtr<SeaDirector::Doom> FilmDoom;
	void WatchEnds();
	/** What the camera is turned to this frame: EyeFacing, and with GrandBody its roll and its shaking (never in EyeFacing, so
	 * that no cut comes of it). */
	FRotator GrandFacing(double BattleT);
	/** And her light guns at the aircraft (25 December, "how about the machine gun fire from the ships"; -TheaterSeaGuns=1): each
	 * stream out of a real gun on her model (AAirStage::LightGunAt), and seen from near a flash of burning gas, gun smoke, brass
	 * and spurts in the sea (battle-fx-ship-guns.json, only with the filmed fires). Off: from two even rows along her decks. */
	bool bLightGuns = false;
	/** And those guns turn and lift after the aircraft they fire at (the same words; -TheaterSeaGunsTurn=1, only with bLightGuns and
	 * the finer ships: AAirStage::SetGunsTurn, Battle/ShipGunMounts.h). Off: they lie as the model was built. */
	bool bGunsTurn = false;
	/** And every other gun of hers (26 December: "make sure all cannons can move around and shoot in a realistic range of motion";
	 * -TheaterSeaSideGuns=1, only with bGunsTurn: AAirStage::SetSideGuns, Battle/ShipSideGuns.h): those along her sides turn to the
	 * enemy ships on their own side and fire, and her heavy rounds at aircraft leave guns that are laid on them, a destroyer's her
	 * main turrets. Off: they stand as the model was built, and those rounds leave her deck. */
	bool bSideGuns = false;
	/** (bSideGuns.) Tells the stage, before it moves the ships, whom each ship's side guns may fire at; and, after, flashes and
	 * sounds the rounds they have fired and sends them on their way (SeaShow's SideRound). */
	void TellSideGuns();
	void PlaySideGuns();
	double SideGunHeardAt = -100.0;
	/** And her men (25 December: "What about soldiers on deck", "Should they be jumping off if going down?"; -TheaterSeaDeckCrew=1,
	 * only with the finer ships: AAirStage::SetCrews, Battle/DECK-CREW.md): a living crew on every deck in place of the model's
	 * still figures. Off: those figures, on the two nearest ships, and empty decks past them. */
	bool bDeckCrew = false;
	/** And their battle stations (-TheaterSeaCrewStations=1, only with bDeckCrew; Battle/ShipCrewStations.h): as the battle opens
	 * only the watch is at its posts, and when the gong rings the others run to theirs. Off: all are there from the start. */
	bool bCrewStations = false;
	/** And a battle he commands opens among them (-TheaterSeaOpening=1, only with FilmMen and bCrewStations; Battle/SeaOpening.h,
	 * Battle/SEA-GRAND.md, "The alarm"): the gong waits for his BEGIN (BeganAt, by RealT; below 0: the card stands), and the film
	 * camera is aboard his flagship as her men run to their guns. Off: it rings a second after the battle opened, behind the card. */
	bool bSeaOpening = false;
	double BeganAt = -1.0;
	/** Whether the gong that calls the crews to their stations is due. */
	bool GongDue() const { return bSeaOpening ? BeganAt >= 0.0 && RealT >= BeganAt + 1.0 : RealT >= 1.0; }
	/** And the sea itself filmed (25 December: "Make the water missed shots dramatic", "Make the waves dynamic hitting the hull";
	 * -TheaterSeaDrench=1, only with GrandBody; Battle/SEA-GRAND.md, "Water over the bow"): low off a bow as it goes into a sea
	 * (with -TheaterSeaSpray=1), and on a deck as the water of a near miss comes down on it (with -TheaterSeaFling=1 and
	 * FilmMen). Off: neither shot. */
	bool bSeaDrench = false;
	/** (bDeckCrew.) The ships whose crews have been told to leave them, and when that was last looked at. */
	TSet<int32> CrewsLeaving;
	double CrewsToldAt = -1.0;
	/** (bDeckCrew.) The men of the show's seen going over the side: how far from there one of her crew stood who is him now (the
	 * board's metres), and since when; he is brought from the one to the other in his first half second (FromTheRail). How far
	 * along her he stood from there he keeps all the way down, and loses little by little as he swims. He falls from the height
	 * he stood at, in his own time: the show's man may be in the sea before he is, or after. */
	struct FOverRail
	{
		FVector Off = FVector::ZeroVector, Along = FVector::ZeroVector;
		double High = 0.0, Faces = 0.0; // (his feet's height as he went, nought where nobody stood; the way he faced)
		double At = 0.0, In = -1.0, Holds = -1.0; // (when he went over, into the water, and first held on to something there)
		bool bIn = false;     // (he is in the water, and has thrown up his splash)
		bool bUnseen = false; // (nobody stood anywhere near, and it would show: he is first seen in the water)
		bool bSlides = false; // (she has rolled over: he slides down her side, drawn with her crew, and goes on from where he went in)
		uint32 Whose = 0;     // (which of her crew he is: AAirStage::CrewSlides)
		FVector Last = FVector::ZeroVector; // (where he was on her side last, the board's metres)
	};
	TMap<int32, FOverRail> OverRail;
	/** How far from where the show has him such a man is drawn (metres; Z above nought while he is still in the air), so that
	 * the white water about him lies where he is (LayRealSea). */
	TMap<int32, FVector> MenAside;
	SeaMarksPool::Shape FoamShape, MarksShape;
	/** (the ship detail plan, round 1) -TheaterSeaShipShade=1: occlusion, contact shadows and shadow quality 3 at sea, the
	 * console's own values kept (KeptShipShade) and given back however the scene ends (EndPlay), and the sun's own contact
	 * shadow (KeptShipContact, below 0 when none is kept) given back with the room. */
	bool bShipShade = false;
	/** (the dramatic moments, item 10) -TheaterSeaTrueSide=1: a torpedo's or shell's hit lists her toward the side it struck
	 * (the show's Fx Normal, StruckSide: worked out in the frame the stage draws her in, Battle/ShipTrueSide.h); by default,
	 * the side her look rolled, as today. */
	bool bTrueSide = false;
	/** (the dramatic moments, item 11) -TheaterSeaGunSmoke=1: a salvo's muzzle smoke the kit's naval rows in seed mode
	 * (SeaParts::NavalRow), only where the kit has its sea lamps (SeaParts::HasSeaLamps; without them the switch is refused
	 * and read as off); by default, the land rows, as today. */
	bool bGunSmoke = false;
	/** (the dramatic moments, item 10) -TheaterSeaLimpLooks=1: a ship leaving the line (the show's LeaveLine) plays one of
	 * the looks for a ship out of the fight (AAirStage::Out: limping, burning, down by the bow, losing steam), her last
	 * blow's (LastStrike); by default none, as today. */
	bool bLimpLooks = false;
	TMap<int32, FString> LastStrike;
	/** -TheaterSeaRealWater=1 (row "realsea"; Brian, 23 December 2026: "lets make the water more real"): the sea of
	 * Battle/FleetSea in place of the stage's flat one: waves that rise and fall, and the bow waves, wakes, tracks, rings and
	 * oil that DrawMarks laid on it as strips painted into them, fires mirrored on them. By default, or where its material is
	 * missing, none: the stage's sea and DrawMarks as before. */
	bool bRealWater = false;
	bool bMarksPutAway = false; // (DrawMarks' two meshes emptied once while the real water is shown)
	TUniquePtr<FFleetSeaSheet> RealSea;
	/** The oil burning round ships that caught fire (the show's OilFire), for its slick and its light on the real water. */
	struct FSeaFire
	{
		FVector2D At = FVector2D::ZeroVector;
		double Reach = 0.0, Lit = 0.0, Until = 0.0;
		FVector2D A = FVector2D::ZeroVector, B = FVector2D::ZeroVector; // (the half axes of the oval its flames stand on)
		bool bTold = false; // (the effects kit has told them; until then a round place of two fifths of Reach)
	};
	TMap<int32, FSeaFire> SeaFires; // (by the kit's own number for it: OilIds and its zone's, StageOil and its ship's)
	static constexpr int32 StageOil = 238000; // (as AAirStage::ShipOut numbers its ships' columns)
	/** -TheaterSeaHull=1 (row "hullsea"; the owner, 25 December 2026: "Make the waves dynamic hitting the hull", "So it just
	 * isn't gliding"; Battle/HULL-SEA.md): the ships ride the waves that are drawn (or, on the stage's level sea, waves made for
	 * them) in place of the show's table, and those climb their sides, break and run off. By default none: as before. */
	bool bHullSea = false;
	TUniquePtr<FHullSeaScene> ShipsSea;
	/** OpenOn, once the sea is chosen (OpenRealSea); and its end, before the real water's. */
	void OpenHullSea(uint64 Seed, const FVector& SunWay);
	void CloseHullSea();
	/** -TheaterSeaSinkFoam=1 (row "sinkfoam"; Battle/HULL-SEA.md, "Ships that go down"): torn white water where the sea closes over a
	 * ship going down, on either sea (AAirStage::SetClosing). By default none: the water cuts her in a clean line, as before. */
	bool bSinkFoam = false;
	/** OpenOn, once the stage is raised: the real water begun with the battle's wind, sky and sun, and the flat one put away. */
	void OpenRealSea(uint64 Seed, const FVector& SunWay);
	/** Each frame, once the eye is aimed: the real water's waves, wakes and fires, and the eye held clear of its crests. */
	void TickRealSea();
	/** The foam that the columns of water left in it and that is still there (the effects kit's SetSeaTakesFoam): the oldest first,
	 * at most MostSeaScars, and none so small that it would not be seen. TakeSeaScars: what fell since the last frame. */
	std::vector<FleetWake::Scar> SeaScars;
	int32 SeaScarsTold = 0; // (how many there have been: each one's own number)
	static constexpr size_t MostSeaScars = 256;
	static constexpr double LeastSeaScar = 1.5; // (metres of reach)
	void TakeSeaScars(bool bPaints);
	/** What the ships do to the water now, for the real water's pictures of it. */
	void LayRealSea();
	/** Of that, the ships' ways through it and the torpedoes' tracks (LayRealSea, LayFoam). */
	void GatherWakes(FleetWake::Scene& Into);
	/** -TheaterSeaFoam=1 (row "seafoam"; the owner, 23 December 2026: "lets make the water more real"), where the stage's own
	 * sea is drawn: the wakes, bow waves and torpedo tracks as Battle/SeaFoam lays them, torn into bubbles and threads by
	 * their own ink (M_SeaFoam, Battle/SeaFoamInk.inl), and the whitecaps near the eye torn alike (AAirStage::TearCaps). By
	 * default, or where that ink is missing, DrawMarks' strips on M_Wake as before. */
	bool bTornFoam = false;
	FleetWake::Scene FoamScene;
	SeaFoam::Sheet FoamSheet;
	/** OpenOn: that ink and its picture; false where the build has none. */
	bool OpenFoam();
	/** The lace, made if it is not there yet (OpenFoam, OpenOil). */
	void MakeLacePicture();
	/** DrawMarks: the ships' foam put into its lists, in the ink's own words (red fresh foam, green old, blue the wave's own
	 * water; the texture place the sky in that water and the sun on the foam). */
	void LayFoam(TArray<FVector>& V, TArray<FVector>& N, TArray<FVector2D>& U, TArray<FColor>& C, TArray<int32>& T);
	/** (tc.Speed.LeanFoam.) The ships' foam the lean way: LayFoam puts nothing into DrawMarks' lists, for it is laid in pieces
	 * (LayFoamLean: false where this picture's goes the old way), and SendFoam writes them in the graphics chip's own form, the
	 * rest of the frame's foam (V, U, C and T, as DrawMarks laid it) after them, and hands them to the mesh. What is kept from
	 * one picture to the next is the triangles, with what they were made for: the pieces' nets and the rest's own. */
	bool LayFoamLean(const SeaFoam::Look& By);
	void SendFoam(const TArray<FVector>& V, const TArray<FVector2D>& U, const TArray<FColor>& C, const TArray<int32>& T);
	bool bFoamLean = false;
	SeaFoam::Pieces FoamPieces;
	SeaFoam::Pieces::Hands FoamHands;
	FSeaFoamCorners FoamCorners;
	std::vector<SeaFoam::Net> FoamNets;
	TArray<int32> FoamRest;
	/** -TheaterSeaOil=1 (row "seaoil"; the owner, 25 December 2026, of ships going down: "Or oil slicks"), where the stage's own sea
	 * is drawn: the trails out of ships' holed sides (SeaShow's OilLeaks) and the slicks where they went down, as Battle/SeaOil
	 * lays them, with their own ink (M_SeaOil, Battle/SeaOilInk.inl). By default, or where that ink is missing, DrawMarks' brown
	 * ovals where ships went down and no trail, as before. */
	bool bSeaOil = false;
	SeaOil::Sheet OilNet;
	SeaOil::Trails OilTrails;
	SeaMarksPool::Shape OilShape;
	/** OpenOn: that ink and its mesh; false where the build has none. */
	bool OpenOil();
	/** DrawMarks, before the foam, which is thin in thick oil: the oil's net laid and sent. */
	void LayOil();
	/** The wind over the board as the oil takes it: the way it blows times metres a second. */
	SeaOil::Wind OilWind() const;
	/** The fires it mirrors. */
	void LightRealSea();
	/** The men who have jumped, and when each reached the water (MenJumping, MenLanded). */
	void SeeMenLand();
	/** (the ocean plan's step 16, 22 December) -TheaterSeaTurrets=1, only with the finer ships (-TheaterSeaFineShips=1), whose
	 * models have turrets of their own: each warship's turrets trained on the ship she fires at, at their own pace and no
	 * further round than they go (TrainTurrets, Battle/ShipTurrets), run back as they fire, and a salvo's flashes at their
	 * muzzles, one turret after another (FlashTurrets), in place of the fixed places along her deck; by default, as today. */
	bool bTurrets = false;
	void TrainTurrets(const SeaShow::ShipOut& Ship);
	void FlashTurrets();
	/** Whether ship Key is drawn with turrets of her own, which TrainTurrets lays. */
	bool HasTurrets(int32 Key) const;
	/** -TheaterSeaBroadside=1 (row "seabroadside"; the owner, 24 December 2026: "should they rock back a little bit"), only
	 * with the filmed fire, whose smoke it is made of: a big gun's fireball turns into its own rolling smoke and beats the sea
	 * under it white (battle-fx-sea-broadside.json), her turrets fire a few hundredths of a second apart and run back in their
	 * true time, and she leans about a degree away from it and settles (Battle/SeaBroadside.h). By default, as today. */
	bool bBroadside = false;
	/** Her lean from her own guns now (degrees, as the show's Heel), and Share of her broadside fired at Bearing off her bow. */
	double LeanOf(const SeaShow::ShipOut& Ship);
	void LeanFrom(int32 Key, double Share, double CalibreMm, double Bearing);
	/** The side of her that a hit's Fx (its Normal) names, as the stage draws her (AAirStage::SideOf): 0 where none. */
	double StruckSide(const SeaShow::Fx& E) const;
	TArray<TPair<FString, FString>> KeptShipShade;
	float KeptShipContact = -1.0f;
	bool bKeptShipContactInWorld = false;
	/** (the ship detail plan, R1.1: the BEFORE reel, Battle/SeaReel.h; review pictures only, with -TheaterSeaBattleShots=,
	 * never in the month's scene) -TheaterSeaReel=: only the shots named (ReelShots) taken, each held after its picture until
	 * ReelHoldUntil (battle seconds) and measured over its frames (ReelHeld, said as the reel moves on), each ship's laying
	 * timed (ReelLaidMs, summed at the end). -TheaterSeaRideStrip=: one shot following ReelRide's ship, a picture and a line
	 * every frame (RideFrame, the next one's number). Both off: none of this is touched. */
	bool bReel = false;
	bool bRideStrip = false;
	std::vector<std::string> ReelShots;
	SeaReel::Ride ReelRide;
	SeaReel::Held ReelHeld;
	std::vector<float> ReelLaidMs;
	double ReelHoldUntil = -1.0;
	int32 RideFrame = 0;
	void ReelPlan();
	void ReelCount(double Took);
	void ReelLaid(int32 Key, const FString& Class, const FString& Nation, double Ms);
	void ReelSayShot(const FShot& Shot);
	void RideStripFrame();
	TArray<FOilLater> OilLater;
	TArray<FFlakLater> FlakLater;
	TArray<FLater> Later;
	/** A take filtered by the family's low-pass table, its filter set again each frame from where the eye is now (a cut
	 * from far to near opens it; the release 2 sound check, 25 Nov). */
	struct FFiltered
	{
		TWeakObjectPtr<UAudioComponent> Player;
		FName Family;
		FVector Where = FVector::ZeroVector;
	};
	TArray<FFiltered> Filtered;
	/** (Row "shipalarm".) What a ship is sounding: moved with her, Along metres ahead of amidships. */
	struct FAboard
	{
		TWeakObjectPtr<UAudioComponent> Player;
		int32 Ship = 0;
		double Along = 0.0;
		bool bHull = false; // (her steel groaning: no alarm, and none is hushed with it)
	};
	TArray<FAboard> Aboard;
	void RefilterSounds();
	TSet<FName> SoundsMissing;
	TSharedPtr<FJsonObject> Mix;
	bool bBattleBedUp = false;
	// The ships' guns at aircraft (Battle/ShipGuns): each stream firing to its battery's sound key, when each battery's
	// next take is due (real seconds) and the take playing, when a heavy gun's boom and a burst were last heard.
	TMap<int32, int32> GunsFiring;
	TMap<int32, double> GunHeardAt;
	TMap<int32, TWeakObjectPtr<UAudioComponent>> GunTakes;
	double ShipGunHeardAt = -100.0;
	double FlakHeardAt = -100.0;
	bool bScreensSaid = false;

	// What the room had before the battle took its place, put back by EndPlay.
	struct FKeptLamp { TWeakObjectPtr<UDirectionalLightComponent> Lamp; FRotator Rotation; float Intensity = 0.0f; FLinearColor Colour; float Temperature = 0.0f; float SourceAngle = 0.0f; FLinearColor SunDisc = FLinearColor::White; bool PerPixel = false; };
	struct FKeptSky { TWeakObjectPtr<USkyLightComponent> Sky; float Intensity = 0.0f; FLinearColor Colour, Lower; bool bLowerBlack = false; };
	struct FKeptHaze { TWeakObjectPtr<UExponentialHeightFogComponent> Haze; float Start = 0.0f, Density = 0.0f, Falloff = 0.0f, MostOpacity = 0.0f; FLinearColor Colour; };
	TArray<FKeptLamp> KeptLamps;
	TArray<FKeptSky> KeptSkies;
	TArray<FKeptHaze> KeptHazes;
	TArray<TWeakObjectPtr<ACampaignEnvironment>> KeptRooms;
	TArray<TWeakObjectPtr<AActor>> KeptHidden;
	TWeakObjectPtr<UDirectionalLightComponent> BattleKey;
	bool bRoomTaken = false;
	bool bHudWasShown = false;
	double RoomCheckedAt = -10.0;

	void TakeTheRoom(double SunAzimuth, double SunElevation);
	void LightTheBattle();
	void GiveBackTheRoom();

	/** The battle's day (the release 2 ocean plan, step 11: Battle/SeaDayCore, the sea scene's light core). Worked out in
	 * OpenOn just after the stage's pinned hour and clamp, and again in TakeTheRoom with the kept fog's own height and the
	 * room's haze as AirHaze left it. Seed mode, the default, is today's numbers: nothing but the "Sea day:" line reads it,
	 * so the scene is today's bit for bit. Field mode (-TheaterSeaDay=field) lights the battle by it: the key lamp on the
	 * field's own sun, moon or the night's glow, unclamped; the lamps' strengths and warmth, the haze, the exposure and the
	 * night grade, the unlit inks, the smoke's hour, the sky the sea mirrors, the night fighting's and the weather's share
	 * of the day, the view under the water's sun, and the night's moon and stars (NightDome). */
	SeaDay::Look Day;
	SeaDay::Field DayField;
	SeaDay::StageSun DaySun;
	SeaDay::Asked DayAsked;
	bool bFieldDay = false;
	/** A night battle by the rules (the row "seanights"): field mode by itself, lit as a film lights a night (SeaDay::FilmNight)
	 * under the film sky's clouds; "-TheaterSeaDay=field" asks for the true, nearly black night instead. */
	bool bFilmNight = false;
	SeaDay::NightFilm NightLight;
	/** The night's own lamps (star shells, searchlights) under a lens opened by its stops: a little more than the stops take. */
	static constexpr double NightLamps = 0.4;
	/** The fires' under the same lens: those burn a few metres off the steel, so less of them is left (at 0.4 a burning bridge
	 * was a white patch; at 0.2 its paint and windows stand). A gun's flash keeps all of its light: it should fill the deck. */
	static constexpr float NightFires = 0.2f;
	// (how much brown a night's gun smoke keeps: the rest is moonlight on grey, FBattleEffects::SetSmokePaint)
	static constexpr float NightSmokePaint = 0.25f;
	// (how much of the moonlight a burning ship's old smoke gives back, FBattleEffects::SetSmokeNight)
	static constexpr float NightSmokeLight = 0.10f;
	/** The sky's cover as it reads (SeaSky's chosen day, as FSeaWeather lays it), 0 to 1: the light core's sky and the
	 * stars' (the cover is counted once, here, never through StarField::Visible as well). */
	double DayCover = 0.0;
	/** The night dome's "when" (the field's place and date, with the light core's sun and moon), and the stars' light
	 * (-TheaterSeaStars=, 1 with field mode). */
	SeaNightSky::When DayWhen;
	double StarStrength = 1.0;
	FSeaNightDome NightDome;
	bool bDomeLaid = false;
	/** OpenOn, after the pinned clamp: the switches, the field (the recording's light, hour and sky as it reads) and the
	 * first working out of the day. */
	void OpenTheDay(const FString& Text, uint64 Seed, double SunAzimuth, double SunElevation);
	/** LookOf on the kept field, the fog's height (metres) and the scene's own sky and haze; the "Sea day:" line. */
	void WorkOutTheDay(double FogZ, const SeaDay::TodayScene& Scene, bool bSay);
	/** Field mode, after the room is taken: the lens's exposure and night grade, the unlit inks, the far smoke's sky. */
	void DressTheDay();
	/** The film sky over this battle (-TheaterSeaClouds=film; Battle/SeaFilmSky), chosen in OpenOn before the sea is raised,
	 * since the lamps, the haze and what the sea mirrors take their shares of light from it. None at night, in field mode, or
	 * without its paint and picture; but a film night (bFilmNight) has its clouds too, with the moon in the sun's place. */
	SeaFilmSky::Day FilmDay;
	bool bFilmDay = false;
	void ChooseFilmSky(const FString& Text, uint64 Seed, double SunElevation);
	/** The key body's way in the world (field mode's sun, moon or glow; the stage's sun in seed mode). */
	FVector DayKeyWay() const;
	/** The sky's light the sea mirrors: field mode's from the day, else SeaParts::SeaSkyLight(), today's, or as much of it as a
	 * film sky leaves. */
	FLinearColor SeaSkyNow() const;
	/** The white of the unlit foam (the vector "Foam" of M_SeaFoam, M_Wake and M_HullWash): their own by day, in the colour of
	 * the night's light in a night battle. */
	FLinearColor FoamWhiteNow() const;

	/** The scene opened on a recording's text (BeginReplay's file, or BeginMonthScene's); Where names it in a warning. */
	bool OpenOn(const FString& Text, const FString& Name, const FString& Where);
	/** The show on to battle time To at once, keeping what lasts (ships gone down, oil burning), the camera cut: a
	 * picture run's skip, or the month's scene's cut between its windows. */
	void SkipTo(double To);
	/** The live battle on to a battle time between two shots of the film (SeaLive::Action::RunOn): what the ships leave behind
	 * them, wakes and funnel smoke, is laid all the way. */
	void RunOnTo(double To);
	/** A convoy's night cut from one stretch of its empty hours to the present (SeaLive::Action::Leapt): the show as it is then
	 * (SeaShow::Show::Leap), every wake as she has laid it since, the camera gone on with the ships, a cut. */
	void LeapTo(double To);
	void LayWakesAnew();
	/** Whether the live battle's last step was such a cut. */
	bool LiveLeapt() const;
	/** Where the south-west corner of his board lies now: a convoy's night has it go north with the convoy (else the origin). */
	FVector2D LiveCorner(double BoardSize) const;
	/** The battle he commands is a convoy's night (its views tell only what his side knows of: SeaShow::Show::bOnlyKnown). */
	bool LiveNight() const;
	/** The oil that caught fire in what was passed over, burning as long as it has. */
	void LightOil();
	/** "-TheaterSeaBench=drop,span" read (Tools/sea_bench.sh): a recording's, or a live battle's from the command line. */
	void TakeBench();
	/** The live battle (SeaBattleLive.cpp), the frame's parts: his orders to the rules, the battle moved on at his pace and its
	 * new views put after Views (the battle time to show; false: he has closed it, and the scene is taken down); the frame's
	 * blows told to the film's camera; his camera's picture (or the film's) and the desk's sight of it; the check's own hand.
	 * Then its screen, the keys, the pointer, the table and the music taken as it opens; a key of the camera's; and the close. */
	bool StepLive(std::vector<SeaFeed::Frame>& Views, double& OutT);
	void LiveNote(const SeaShow::Show& Show, double BattleT);
	void LiveAim(const SeaShow::Show& Show, double BattleT, FVector& From, FVector& To, double& Lens, bool& bOutCut);
	/** (The row "seaunder", U1 hook.) The picture from under the water in a battle he commands: the film's own (an attack, a depth
	 * charging), or his own dive (U) until his hand is on the camera again; its window told (UnderWindow). False: the surface's.
	 * And from where a dive looks for the nearest boat: the piece he follows or has in hand, else the water he looks at. */
	bool LiveBelow(const SeaShow::Show& Show, double BattleT, bool bRolls, SeaLiveEye::Shot& Out);
	FVector LiveDiveFrom() const;
	/** (bSeaOpening.) The film of his men running to their guns, while the desk leaves it the picture: this frame's. False: his own
	 * view's, or the ordinary film's. */
	bool OpensOn(const SeaShow::Show& Show, double Dt, SeaLiveEye::Shot& Out);
	/** Where the sun stands for the film cameras: from there on the board, degrees from north toward east, and so high. False: straight
	 * above, or not known. */
	bool FilmSun(double& OutFrom, double& OutUp) const;
	/** The camera has just cut (only with GrandBody): the ships, their guns and their men as they are to be seen from there, in
	 * this same picture; and a gun it goes to is on its plane already. */
	void LiveCut(double BattleT);
	void DriveLive(double BattleT);
	void ShowLiveScreen();
	/** What a convoy night's screen asks of this scene: its desk, and the camera's keys, slides and wheel. */
	FConvoyDeskHost NightHost();
	void TakeLiveHands();
	bool LiveKey(SeaFreeEye::KeyName Key, bool bDown, bool bShift, bool bRepeat, bool bChord);
	SeaFreeEye::Hands* LiveHands();
	void CloseLive();
	/** TC.battleEnd's answer as it came (empty: none), and HandBack run with it, once. */
	FString LiveAnswer() const;
	void GiveBack(const FString& Answer);
	TSharedPtr<FSeaLivePart> LivePart;
	/** A live battle is being opened or fought in this scene. */
	bool bLiveBattle = false;
	FString PendingLive;
	/** The month's scene (BeginMonthScene): its windows played in turn, the pace of the one in hand, the caption and
	 * the end. Each tick before the show is stepped; true where it cut ahead. */
	bool RunMonthScene();
	/** The month's scene closed (its end, or a key's): the screen, the keys and the pointer, the table, the music and
	 * the campaign's own eye given back, the scene taken down. */
	void EndMonthScene();
	bool bMonthScene = false;
	/** The window in hand (field.staged.beats); when the caption came up and when the scene ends (the real clock); the
	 * caption's lines; whether the scene holds the keys and the pointer (its screen focused), and the table put away. */
	int32 BeatAt = 0;
	double CaptionAt = -1.0, MonthEndsAt = -1.0;
	TArray<FString> Caption;
	bool bOwnInput = false;
	bool bTablePutAway = false;
	bool bMonthEnding = false;

	/** Hands the show every view it needs to show battle time T (one view in hand ahead of it, as the cloud test does). */
	void Feed(double T);
	/** The show to battle time T, its ships steered on the stage and its effects played (bSkip: a picture run skipping
	 * ahead, only what lasts is kept). */
	void StepTo(double T, bool bSkip);
	void LayAndSteer();
	void PlayEffects(bool bSkip);
	/** (bDeckCrew.) Each ship whose men leave her has her crew told, once, and the show which side they gather at. */
	void TellCrews();
	/** (bSeaDrench and bDeckCrew.) The column of a shell that missed goes up on the board at (X, Y), a row of SeaSplashRows: the men
	 * of the ships its water comes down on hunch under it. */
	void SplashCrews(const char* Row, double X, double Y);
	/** (bDeckCrew.) The show's men who go over the side now begin where one of her crew stood: MenJoined is filled with them
	 * all, and those moved, only while there are any on their way (as DrawWrecks joins a struck boat's hands to them). And each
	 * who goes into the water throws up a splash (with the filmed columns: the row man_over of battle-fx-crew.json). */
	void FromTheRail(const std::vector<SeaShow::ManOut>& ShowMen, std::vector<SeaShow::ManOut>& MenJoined);
	void DrawPlanes();
	void LayWakes();
	void DrawMarks();
	/** (the release 2 ocean plan, step 1(a)) DrawMarks' end under -TheaterSeaMarksPool=1: the frame's foam (FV...) and marks
	 * (DV...) sent to their meshes, each kept while its shape holds, the marks taking the foam too where there is no wake
	 * ink, as today. */
	void DrawMarksPooled(const TArray<FVector>& FV, const TArray<FVector>& FN, const TArray<FVector2D>& FU, const TArray<FColor>& FC, const TArray<int32>& FT,
		TArray<FVector>& DV, TArray<FVector>& DN, TArray<FColor>& DC, TArray<int32>& DT, bool bInk);
	/** One mesh's frame sent: made afresh when its shape is new or changed (as today), its points sent again in place while
	 * the shape holds, cleared once when there is nothing to draw. U: the frame's UVs, or none (the marks' mesh has none). */
	void PoolMarks(SeaMarksPool::Shape& Into, UProceduralMeshComponent* Mesh, const TArray<FVector>& V, const TArray<int32>& T, const TArray<FVector>& N, const TArray<FVector2D>& U,
		const TArray<FColor>& C, UMaterialInterface* Ink);
	/** Where ships went down: rafts, boats, wreckage and the men in the water (SeaShow's Floats and Men). */
	void DrawWrecks();
	/** The pose bank's copies for one mesh (SeaParts::SailorKey), made if Builds allows (-1 not yet, -2 never). */
	int32 SailorCopy(int64 Key, int32 File, int32 Dress, int32 What, int32 Pose, int32 Lod, bool bMirror, bool bOiled, int32& Builds);
	/** A banked man's copy put away (shrunk where he was, its slot kept for the next). */
	void SailorAway(FBankedSailor& Man);
	void RunTrails();
	/** The show played through on its own once (it is the same show every time), to find its moments: the shots. */
	void PlanShots();
	void AimEye();
	bool ShotEye(const FShot& Shot, FVector& OutEye, FVector& OutLook, double& OutLens);
	void TakePictures();
	void Quit(const FString& Why);
	/** The frame-time line (the production lead, 22 November: the real frame cost of each battle kind): how many frames,
	 * and their mean, middle, 95th and 99th in the hundred and worst times, once a battle. */
	void SayFrameTimes();
	/** (the release 2 ocean plan, step 0) The frames by thread (Battle/SeaFrames) and the sea's tier and switches in force
	 * (Battle/SeaLookSwitches), each on a line of its own, after the frame-time line. */
	void SayThreadsAndLook() const;
	/** The screen on the viewport and off it. */
	void ShowScreen();
	void HideScreen();
	/** The bar's knot toward the view's at the moment shown (SeaFeed::KnotOf), on the screen's clock: about a second and
	 * a half to arrive, every move alike, the break's too (the UI director); at once across a picture run's skip. */
	void MoveKnot(double RealDt, bool bAtOnce);
	/** The torpedo words (Battle/SeaWordsCore) for the moment shown, each tag put on the screen through the eye just aimed. */
	void PlaceTorpedoWords();

	/** A one-shot at a world point, in a distance family of the mix, heard after its flash. BigWithin: heard this near
	 * (metres) it is a big moment, and the sea's beds give way to it (row "deepsound"; 0: none). */
	UAudioComponent* Sound(const FName& Name, const FVector& Where, const FName& Family, float Volume = 1.0f, bool bFlashFirst = true, double BigWithin = 0.0);
	/** The take itself started now (Sound, once it has crossed the water). */
	UAudioComponent* SoundNow(const FName& Name, const FVector& Where, const FName& Family, float Volume, double BigWithin);
	/** (Row "deepsound".) One of a row's takes in place of today's: false where today's is to play. */
	bool SoundDeep(const DeepSound::Choice* Row, const FVector& Where, const FName& Family);
	/** (Row "deepsound".) The beds dipped after a big moment, the far fleets' bed; and the loops of the ships that burn. */
	void DeepBeds(double Dt);
	void DeepFires();
	/** (Row "shipalarm", Battle/ShipAlarm.h.) Each frame: the alarms and shouts due now begun on their ships, those that
	 * sound moved with them, and one cut short whose ship is lost. */
	void ShipAlarms();
	/** (Row "seaclose", Battle/SeaClose.h.) Each frame: the waves on the ships' sides, the water of the misses coming down, the
	 * ships that fill and go under and the men who run, heard from where the eye is. */
	void SeaFromClose();
	/** A ship's light gun firing this step (its stream's key, ShipGuns::KindSlot of its kind, its slot: 0 hmg, 1 aa25, 2 aa40, its rounds'
	 * metres a second), heard as her battery of that kind; and ceasing fire, the battery's take faded once its last mount is silent. */
	void GunFired(int32 Key, int32 Slot, const FVector& At, double Mv);
	void GunStopped(int32 Key);
	/** (Row "deepsound", shipLightGuns, Battle/ShipGunSound.h.) Each frame: the light guns' takes due now begun, and those of a
	 * battery fallen silent let go. */
	void LightGunsHeard();
	USoundBase* SoundOf(const FName& Name, bool bLoop = false);
	USoundAttenuation* FamilyOf(const FName& Name);
	void Beds();
	/** (Release 2, rows "layeredscore" and "battleair".) The battle's layered music and its background; null with both
	 * off. SoundHeat: how thick the firing is, each salvo adding to it and all of it fading over some ten seconds. */
	TSharedPtr<class FBattleSoundtrack> Soundtrack;
	double SoundHeat = 0.0, BedsBackDb = 0.0;
	void PlaySoundtrack(double Real);

	FVector World(double X, double Y, double Z) const;
	FVector WorldVector(double X, double Y, double Z) const;
	/** The board point (metres) under a world point. */
	FVector BoardOf(const FVector& WorldAt) const;
};
