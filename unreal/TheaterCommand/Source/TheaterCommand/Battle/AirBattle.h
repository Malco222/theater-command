#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Battle/AirRough.h"
#include "Battle/AirTurret.h"
#include "Effects/BattleEffects.h"
#include "GameFramework/Actor.h"

#include <string>
#include <vector>

#include "Tasks/Task.h"
#include "AirBattle.generated.h"

class AAirStage;
namespace AirLooks { struct Coloured; } // (Battle/AirLooks.h: a painted nose art panel, the row flyNoseArtSkin)
class UTexture2D;
class ACampaignEnvironment;
class ACampaignMapActor;
class FJsonObject;
class ACameraActor;
class FCampaignSession;
class SAirBattleScreen;
class SWidget;
class UAudioComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UProceduralMeshComponent;
class UDecalComponent;
class UInstancedStaticMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
namespace AirShow { struct Fx; struct Shape; struct Group; struct PlaneOut; struct Ship; struct Thing; }
namespace AirSheen { struct Sheen; struct OwnFinish; struct FillTune; } // (Battle/AirSheen.h: the rows flyB17Sheen, flyMustangMetal, flySkyFill)
namespace AirHull { struct FLaying; struct FSooting; struct FTearing; struct FLook; struct FPack; } // (Battle/AirHull.h: the rows flyB17New and flyTornOff)
namespace AirSky { struct DeckShade; } // (Battle/AirSky.h)
namespace AirShore { struct Box; } // (Battle/AirShore.h)
namespace DeepSound { struct Choice; struct Blaze; struct Fire; } // (Battle/DeepSound.h: the row "deepsound")
namespace AirHullOwn { struct Dirt; } // (Battle/AirHullOwn.h: how worn one of her raid is)
class USceneComponent;
class USkyLightComponent;
class USpotLightComponent;
class USoundAttenuation;
class USoundBase;
struct FAirBattleState;
struct FAirLandMade;
struct FAirDeckTops;
struct FAirHomeMade;
struct FAirTownMade;
struct FTheaterPuffFrame;
class UTexture2D;
class UTheaterPuffMesh;

/**
 * An aircraft model's places for an ace's victory marks (its file's tally.kills, the modeller's): each slot in the
 * shape's own frame (engine units, nose toward -X, right hand at -Y) with the way out of its skin there, the paint under
 * it, and the painter's hand (lean in degrees, size, along and up in metres) where the file gives one; half a mark's
 * width in engine units; and whether the paint there is light (L* 50 or more), so the sheet's light set is used.
 */
struct FAirTallySide
{
	TArray<FVector> At;
	TArray<FVector> Out;
	TArray<FColor> Skin;
	TArray<FVector4> Hand;
	double Radius = 0.0;
	bool bLight = false;
	FString Habit;  // the model's tally.habit: victims, bombs, own, or bars (a bar a kill on the rudder)
	int32 PerRow = 10;  // the model's kills.per_row (the Spitfire's nine: her number covers a tenth column)
	/** Engine units for one of the file's metres (the shape's own scale: a stand-in sized to the battle's span). */
	double Scale = 100.0;
	/** His name's line (the file's tally.name, battle-models/air-next/ACES.md): points on the middle of the capitals'
	 * height from its front to its back, each with the way out of her skin there, in the shape's frame; how far each is
	 * aft of the front, in the file's metres; the capitals' height wanted and the least it may be set at, and the
	 * line's length, in the file's metres; and the paint under its middle. Empty where the file has none. */
	TArray<FVector> Line;
	TArray<FVector> LineOut;
	TArray<double> LineAft;
	double Cap = 0.05;
	double CapMin = 0.035;
	double Long = 0.0;
	FColor NameSkin = FColor(96, 96, 96, 255);
	/** The rudder's bars (the file's tally.rudder: Germany's habit, a white bar a kill, first from the front), in the
	 * shape's frame, with the paint under each; half a bar's height in engine units. */
	TArray<FVector> Bars;
	TArray<FVector> BarsOut;
	TArray<FColor> BarsSkin;
	double BarRadius = 0.0;
};

/**
 * The air battle's 3D scene (the air battles thread's 3D handoff, sections 1 to 10; ruling 238 for Pearl Harbor and
 * Midway). The battle itself is the rules' (src/battle/air): this scene asks it for a view a battle second, hands the
 * views to the flight core (AirShow), and draws what the core says: every aircraft of every formation flying as an
 * aircraft flies, its guns, the hits, the falls, the parachutes, the flak, the bombs, the smoke; the set piece's stage
 * and its ships under them; the sound. The screen's words and clock are AirDesk's; SAirBattleScreen draws them.
 *
 * Two feeds, one scene:
 *  - A recorded battle (Content/Data/AirBattles/<key>.json, written by tools/air-record on the rules branch),
 *    "-TheaterAirBattle=<key>" on the command line: played back as it was fought, the orders strip shown but not taken.
 *    With "-TheaterAirBattleShots=<folder>" it takes the art director's pictures there and quits.
 *  - The live battle, BeginLive: TC.airStart, then TC.battleTick a frame (kept a battle second ahead of what is shown),
 *    TC.battleOrder for his orders and TC.battleEnd for the after card (handoff section 1; land's battle-bridge.ts and
 *    the air diff must be in the rules bundle).
 *
 * The world: X up the board (the board's north), Y across it (the board's east), Z up from the sea, 100 units a metre;
 * a heading clockwise from north is Unreal's yaw. The actor stands at the origin, unturned, as the stage does.
 */
UCLASS()
class THEATERCOMMAND_API AAirBattle : public AActor
{
	GENERATED_BODY()

public:
	AAirBattle();

	/** "-TheaterAirBattle=<key>" on the command line (oahu, midway-fleet). */
	static bool WantsReplay(FString& OutKey);
	/** Plays a recorded battle. False, with a warning, if the file is missing or unreadable. */
	bool BeginReplay(const FString& Key);
	/** The same, two seconds in, once the table and the hour's light are up (so that they are put away after). */
	void ReplayWhenReady(const FString& Key);
	/** Opens the live battle for a raid (TC.airStart(kind, target, ids)): Kind "bomb", "superiority" or "ship". */
	bool BeginLive(FCampaignSession* InSession, const FString& Kind, int32 Target, const TArray<int32>& Ids);
	/**
	 * (Release 2) The same, opened by any of the rules' calls that answer { sky, view } as TC.airStart does: a battle of
	 * your own is TC.customAirStart(spec). False where the call fails or opens nothing.
	 */
	bool BeginLiveCall(FCampaignSession* InSession, const FString& Function, const FString& ArgumentsJson);
	/**
	 * (Release 1.6) His own raid handed back to the campaign (the controller's FlyLive sets it before BeginLive): run once
	 * at CONTINUE on the after card, with the table shown again, given TC.battleEnd's answer as the rules gave it (what
	 * TC.act answers for the raid, its after card beside it), or empty where the battle closed without one.
	 */
	TFunction<void(const FString&)> HandBack;
	/**
	 * (Release 1.6) The switch for a campaign's day raids and fights for the sky flown by him (FLY IT YOURSELF on the raid
	 * card): the Battle rules card's "Fly raids yourself" (FLandLive's rule "flyLive"), off until he switches it on;
	 * "-TheaterAirCampaignLive" turns it on for one run, "-TheaterAirNoCampaignLive" off. Off: FLY THE RAID only.
	 */
	static bool CampaignLiveOn();
	/**
	 * (Release 2) The switch for a campaign raid of one kind flown by him (the every-kind contract's section 1, each kind
	 * its own row on the Battle rules card): "bomb" and "superiority" read "Fly raids yourself" (as CampaignLiveOn()),
	 * "ground", a raid on troops, reads "Fly raids on troops yourself" (FLandLive's rule "flyTroops", off until it passes;
	 * "-TheaterAirRuleTroops" on for one run, "-TheaterAirNoRuleTroops" off); "night" reads "Fly night raids yourself"
	 * (the rule "flyNight", off until Brian has seen it and said yes; "-TheaterAirRuleNight" on for one run,
	 * "-TheaterAirNoRuleNight" off); any other kind false. Battle/AirBattleTroops.cpp.
	 */
	static bool CampaignLiveOn(const FString& Kind);
	/**
	 * (Release 2, the scramble offer; Brian, 24 November 2026 22:21Z: "i want every air battle playable".) The switch for
	 * the enemy's raids he meets himself: the Battle rules card's "Scramble your fighters" (FLandLive's rule "flyDefend"),
	 * off by default; "-TheaterAirRuleDefend" turns it on for one run, "-TheaterAirNoRuleDefend" off. On, the month may
	 * stop on a SCRAMBLE card where an enemy raid meets his fighters, and TC.scrambleStart opens the battle with his side
	 * the defender (BeginLiveCall). Off: his staff meets every enemy raid, as before.
	 */
	static bool DefendOn();

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	// What the battle screen reads and asks.
	const FAirBattleState* GetState() const { return State.Get(); }
	/** Drag with the left button: the camera turns round what it looks at (pixels of the viewport). */
	void Orbit(const FVector2D& DeltaPixels);
	/** The wheel: nearer or farther. */
	void Zoom(float Steps);
	/** His hand has moved the mouse, or pressed one of its buttons or a key: the row "flyRoam" gives him his own camera back
	 * and waits (AirBattleRoam.cpp). Nothing else reads it. */
	void HandMoved();
	/** A nation's flag of the period as the table paints it (the release 1 card's own), for the ends of the tug-of-war
	 * bar; null with no table in the world or no tag. */
	UTexture2D* FlagPicture(const FString& Tag);
	/** A left click: the group whose tag is under it in hand (bAdd: added to the hand), or none; in the close view the
	 * ride moves to that squadron too. */
	void PickAt(const FVector2D& Pixel, bool bAdd);
	/** A double click on a tag, his or the enemy's: the chase view, riding behind that squadron's leader. */
	void RideAt(const FVector2D& Pixel);
	/** A right click: attack the enemy group whose tag is under it, or patrol the sky there. */
	void OrderAt(const FVector2D& Pixel);
	/** A button of the orders strip, or its key: "hold", "breakoff", "breakoffall", "staff", "close", "ahead", "hunt",
	 * "jettison", "low", "middle", "high", "ride" (the close view on or off), "ride:next" and "ride:prev" (the next or
	 * the last aircraft of the squadron ridden), "ride:down" and "ride:up" (the next or the last squadron), "continue";
	 * (release 2) "strafe", on a raid on troops: his fighter groups in hand sent down the column's road. */
	void Press(const FString& Button);
	/** 0 (held), 0.5, 1, 2 or 4. */
	void SetSpeed(double Speed);
	/** The question standing answered: yes (HAND IT OVER, BREAK OFF ALL) or no (KEEP FIGHTING, Esc). */
	void Answer(bool bYes);

	// ---- What the plainer screen asks besides (release 2, the row "flyClearHud"; Battle/AirBattleHud.cpp). With the row
	// off none of it is called. ----
	/** The row: "A plainer screen in the air", read by the screen as a battle opens it. */
	static bool ClearHudOn();
	/** (release 2, the row flyFirstOrders; off, none of it does anything) FirstWordOffered: the opening film asks whether his
	 * fighters are to climb above the enemy first. GiveFirstWord: he says so, and the film runs on. FirstWordStep, after each
	 * step of the show: the squadrons that can go up now are sent, and what came of it is told as the formations meet. */
	bool FirstWordOffered() const;
	void GiveFirstWord();
	void FirstWordStep();
	/** (release 2, the row flyOrderWords) The one line his result's card gives after a day that went badly (Battle/AirNextTime). */
	void TipFor();
	/** (release 2, the row flyStraightIn; off, none of it does anything) FilmCuts: the opening film is over, or he has ended
	 * it, with the formations still apart, so the battle goes to where they meet behind a blink of black. FilmStep, each
	 * frame after the cut's own step: under the whole black the film is put away with no glide. StraightOn, after the
	 * show's own step: the hidden stretch flown on, as far as one frame has time for. */
	bool FilmCuts() const;
	void FilmStep();
	void StraightOn();
	/** A squadron taken by its number, its card or its mark on the map, as a click on its tag takes it (bAdd: added to the
	 * hand); one of the enemy's is watched, never taken. */
	void TakeSquadron(int32 Id, bool bAdd);
	/** (Release 2, the row flyWingCards) The squadrons of one card taken together (Battle/AirWings), the eye with the first.
	 * With just those in hand already, the eye goes on to the next of them: a formation fights spread over the sky. */
	void TakeSquadrons(const std::vector<int>& Ids, bool bAdd);
	/** The others whose name stood with this one's under a click (FTagBox::With), added to the hand. */
	void TakeWithIt(const FVector2D& Pixel, int32 Id);
	static bool WingCardsOn();
	/** (Release 2, the row flyAllFighters) All his fighter squadrons taken with the key 0; pressed again, those not in a
	 * fight (Battle/AirHand). A squadron followed stays followed. */
	void TakeFighters();
	static bool AllFightersOn();
	/** (Release 2, the row flyNextMoment) The key N: the eye goes to what matters most now and stays with it, his squadron
	 * or the enemy's (Battle/AirMoments says which); in the film view it rides there. Nothing is ordered, and the hand
	 * stays as it is. ReadMoments, once a frame after the tags: what there is to go to. */
	void NextMoment();
	void ReadMoments();
	/** The same key where all is quiet: the stretch is flown behind the blink that leads from the opening film into the
	 * fight (StraightOn; the row flyStraightIn), until something can happen (AirMoments::CalmFor), and no fight is passed
	 * over. PassGoesOn: whether it still may; asked before each step of it. CalmNow: for how long nothing can happen, 0
	 * where the clock is not his to move. */
	void PassQuiet();
	bool PassGoesOn();
	/** (The row quietpass) The same key pressed for him: each frame of his screen, Real seconds; bIdle: he touches nothing and
	 * nothing on the screen waits for him; bTouched: he moves the pointer or presses a key. */
	void Watches(double Real, bool bIdle, bool bTouched);
	double CalmNow() const;
	static bool NextMomentOn();
	/** The hand emptied (Esc). */
	void LetGoOfHand();
	/** Ridden behind its leader, his or the enemy's, as a double click on its tag. */
	void RideSquadron(int32 Id);
	/** LOCK ON: flying with the leader of the squadron in hand (else the one followed or ridden, else his first); again,
	 * let go. Needs the row flyLockOn. */
	void LockSquadron();
	/** The words under a pointer that rests on a ship: what she is, and that a click stays with her (none: no ship there, or
	 * the camera is not free to go to her). */
	FString ShipHint(const FVector2D& Pixel) const;
	/** A right click on the map of the sky: attack the enemy's squadron Target, or patrol at the board's place. */
	void OrderOnBoard(double X, double Y, int32 Target);
	/** Where the eye is over the board (metres) and which way it looks (degrees, 0 north, clockwise). */
	bool EyeOnBoard(double& OutX, double& OutY, double& OutHeading) const;
	/** A line said in the orders' own place, as "That order cannot be given now." is. */
	void Tell(const FString& Words);

private:
	TSharedPtr<FAirBattleState> State;
	FCampaignSession* Session = nullptr;
	/** (Release 1.6) TC.battleEnd's answer for a live battle, as given, for HandBack. */
	FString EndReply;
	/** (Release 1.5) TC.battleTick's failures in a row (a throw, or an answer with no view the scene can read), and the
	 * wall-clock second of the first of them: 0 and -1 while it answers. */
	int32 TickFailures = 0;
	double TickFailingSince = -1.0;
	/** (Release 1.5) The wall-clock second the raid was stopped because its rules kept failing: the note is up, and a few
	 * seconds on the scene closes with no result (WayOut). -1 while it flies. */
	double BrokenAt = -1.0;
	TUniquePtr<FBattleEffects> Effects;
	/** The effects on the ground and the sea (bomb bursts, crashes, splashes, fires, the stage's oil): a kit of their
	 * own, so that seen from above the clouds they are drawn under them, and the air fight over them. */
	TUniquePtr<FBattleEffects> GroundFx;
	TWeakObjectPtr<UProceduralMeshComponent> GroundFxMesh;
	/** The air kit's mesh: drawn over the clouds while the eye is over them, behind them while it is under them. */
	TWeakObjectPtr<UProceduralMeshComponent> AirFxMesh;
	/** Which is drawn over which this frame: 1 the eye over the clouds, 2 under them, 0 not yet set. */
	int32 SkyOrder = 0;
	TSharedPtr<SAirBattleScreen> Screen;
	/** What holds the screen on the game's viewport: it draws the screen a size larger (ShowScreen). */
	TSharedPtr<SWidget> ScreenFrame;

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;
	UPROPERTY()
	TObjectPtr<AAirStage> Stage;
	UPROPERTY()
	TObjectPtr<ACameraActor> Eye;
	/** One mesh an aircraft, by the flight core's key, and the model and span it was made as. */
	UPROPERTY()
	TMap<int32, TObjectPtr<UProceduralMeshComponent>> Planes;
	/** Painted sheets for any other aircraft (AirBattleSkins.inl, Battle/AirHullKinds.h; AIR-SCENE.md item 120, "Any other
	 * aircraft"): a type of them, and one nation's aircraft of it, its four inks (HullInks' places) in its colours and the four
	 * again for each of AirGrit's shares of the dirt. What they point to is kept by SkinKept. */
	struct FSkinKind;
	struct FSkinSet
	{
		TSharedPtr<FSkinKind> Of;
		TArray<UMaterialInstanceDynamic*> Inks, Worn;
		bool bTwoSheets = true;
	};
	/** The row "flyFarPaint" (AirBattleFar.inl, Battle/AirFar.h): a painted type past 300 m in a nation's colours, her far skin,
	 * its inks in AirFar::Part's order, how far she reaches to one side and whether her second sheet is her own (AirFar::Make);
	 * and one of the battle's shapes of her with its paint on, a mesh a level. What they point to is kept by FarKept. */
	struct FFarSet
	{
		TSharedPtr<const AirHull::FPack, ESPMode::ThreadSafe> Pack;
		TArray<UMaterialInstanceDynamic*> Inks;
		double Half = 24.0;
		bool bTwoSheets = true;
	};
	struct FFarPaint;
	/** What each aircraft's mesh was made as; whether it has a far shape (section 0) and its near one made (section 1),
	 * and which is shown. */
	struct FPlaneMade
	{
		FString Model;
		double Span = 0.0;
		FString Shape;
		bool bTwoShapes = false;
		bool bNearMade = false;
		/** It is the finer B-17 (Content/Models/B17Fine.json, the rule "b17Fine"): its close-up copy counts toward the
		 * most a battle makes (B17FineNearMost). */
		bool bFine = false;
		/** It is one of the finer bombers and attack aircraft (He111Fine, StukaFine, SturmovikFine, BomberFine, LancasterFine, DauntlessFine, KateFine, ValFine; the rule
		 * "flyPlanesFine"): its close-up copy counts toward the most a battle makes of them (PlanesFineNearMost). */
		bool bPlanesFine = false;
		bool bNear = false;
		/** It casts its shadow (made casting; AirParts::ShadowFarM). */
		bool bShadow = true;
		/** Its airscrews' turning discs, one an engine, shown with the near shape (Brian 11-20 14:20Z: "the japanese
		 * zero's propeller didnt spin"); and where in its turn each aircraft's screws start, so that no two turn as one. */
		TArray<TWeakObjectPtr<UProceduralMeshComponent>> Discs;
		double Phase = 0.0;
		/** Each disc's engine (from 1, the model's engine.N), taken when its discs are first turned; and whether it is
		 * shown standing still (its engine dead and feathered: its blades, section 1, in place of the turning disc). */
		TArray<int32> DiscEngine;
		TArray<bool> DiscStill;
		/** Its near shape has a bay (sections 2 and 3 its doors, 4 its racked load); the doors' opening as last drawn,
		 * 0 shut to 1 open; and its load gone with its stick. */
		bool bBay = false;
		double BayShown = 0.0;
		bool bBombsGone = false;
		/** The row "flyBombLook": her load as the real bombs hang (AirParts::Hungs, by this key; empty: her file's own, as
		 * before), in section 4; how many of it are drawn gone; and whether it is shown (her doors open, or slung outside). */
		FString Hung;
		int32 HungAway = 0;
		bool bHungShown = false;
		/** The row "flyGlass": her near shape's panes are see-through (section 7; section 8 the walls about them, facing in). */
		bool bGlass = false;
		/** The row "flyGunsTurn": her near shape's guns are pieces of their own (section 9 on, one a mount, Battle/AirTurret);
		 * how each stands, and the air time they were last stepped (below 0: not since she came near). */
		bool bGuns = false;
		std::vector<AirTurret::Laid> GunsLaid;
		double GunsAt = -1.0;
		/** The row "flyB17New" (AirBattleHull.inl): her near shape is drawn by meshes of her own on her painted sheets, one a
		 * part (HullNames; a part that turns apart from her body), and the paint laid over her body; her near shape's
		 * sections 1 to 3 and 9 on are not made. */
		bool bHull = false;
		TArray<TWeakObjectPtr<UStaticMeshComponent>> HullParts;
		/** (any other painted aircraft, AirBattleSkins.inl: HullParts and HullInk are hers too) Her type's sheets and meshes;
		 * null for the new B-17. */
		TSharedPtr<FSkinSet> Skin;
		TWeakObjectPtr<UStaticMeshComponent> HullInk;
		/** What she alone wears (Battle/AirHullOwn.h): her group's letter, her own, her number, her raids, her mended panels. */
		TWeakObjectPtr<UStaticMeshComponent> HullOwnInk;
		/** The row "flyTornOff": her parts that have torn away (AirHullTear::Part, a bit each), HullParts then being those left
		 * and what their breaks show; the airscrews that went, until the piece they went with takes them; and the soot
		 * behind each dead engine, and its stage (0 none). */
		int32 HullGone = 0;
		TArray<TWeakObjectPtr<UProceduralMeshComponent>> HullLoose;
		TWeakObjectPtr<UStaticMeshComponent> HullSoot[4];
		int32 HullSootAt[4] = { 0, 0, 0, 0 };
		/** Drawn this frame as a copy (AS1: PlaneCopies), its own mesh hidden; as a copy of its light shape (past
		 * AirLight::LightFromM); and where it was drawn the frame before, as a copy or on its own mesh, for the copies'
		 * motion (bWas false: not drawn the frame before). */
		bool bCopy = false;
		bool bLight = false;
		/** (the row "flyFarPaint") Her shape painted past 300 m (null: not a painted aircraft), the level she was last drawn at
		 * (-1: none yet), and whether her own mesh is shown beside her copy for a stopped airscrew's blades alone. */
		TSharedPtr<FFarPaint> Far;
		int32 FarLevel = -1;
		bool bBlades = false;
		FTransform Was;
		bool bWas = false;
		/**
		 * Where rounds have struck it (Brian, 22 November 04:12Z: "if a plane gets hit make sure the bullet holes and
		 * damage shows on the wing or fuselage"): each strike in its mesh's own frame (engine units, its nose toward
		 * -X), and once laid on its skin, the way out of the skin there; the half width of its soot and the share of
		 * that its hole takes (metres); which ink it wears (0 a rifle or machine-gun round, 1 a cannon shell, 2 a
		 * heavy shell or flak); and its decal while the aircraft is near the eye (AirBattleMarks.cpp). Kept for the
		 * aircraft's whole flight, at most MostMarks of them, the bigger strikes kept when it is full.
		 */
		struct FMark
		{
			FVector At = FVector::ZeroVector;
			FVector Out = FVector::UpVector;
			bool bOnSkin = false;
			double Soot = 0.2, Hole = 0.3;
			int32 Kind = 0;
			int32 Turn = 0;
			TWeakObjectPtr<UDecalComponent> Decal;
			/** (the row "flyHitSkin") her paint where it lies, taken from the skin it was laid on, for its soot */
			FColor Skin = FColor(80, 82, 60);
			/** Laid on a pane of hers: a star of cracks, no hole in metal and no soot (AirLooks::LayCrack). */
			bool bPane = false;
			/** (the row "flyHitSkin") its mark as laid where it lies, bent along her skin or her pane and ending at its edge. */
			TSharedPtr<AirLooks::Coloured> Laid;
		};
		TArray<FMark> Marks;
		/** (the row "flyHitSkin", Battle/AirLooks.h) Her strikes laid as a mesh of their own on her own ink, near shape or
		 * far, and how many it holds (rebuilt when more are laid on her skin); and which shape her strikes were laid on (0
		 * near, 1 far, -1 none yet: when she is drawn with the other, each is laid again on that one's skin). */
		TWeakObjectPtr<UProceduralMeshComponent> StrikeSkin;
		int32 StrikeSkinLaid = 0;
		int32 StrikeSkinShape = -1;
		/** Its ace's victories painted on its side (AirBattleTally.cpp), made once when first near the eye; tried says
		 * it was looked at, painted or not. */
		TWeakObjectPtr<UProceduralMeshComponent> Tally;
		bool bTallyTried = false;
		/** How big each part of it is, in metres, for its strength on the screen: section 0 a kill mark across, 1 his
		 * name's capitals, 2 a rudder bar's height (0 where none is painted). */
		double TallySize[3] = { 0.0, 0.0, 0.0 };
		/** Its nose art (AirBattleNoseArt.cpp, release 2), made once when first near the eye: its painting on its model's
		 * panels, port and starboard where it is worn on both; tried says it was looked at, painted or not. */
		TWeakObjectPtr<UProceduralMeshComponent> NoseArt;
		bool bNoseArtTried = false;
		/** Its far airscrews on its own mesh (the row "flyPropSpin", FarScrews): made; shown; which are drawn still (a bit a
		 * screw: its engine dead and feathered); and each screw's engine (from 1), taken when first needed. */
		bool bFarScrews = false;
		bool bFarShown = false;
		int32 FarStill = 0;
		TArray<int32> FarEngine;
	};
	TMap<int32, FPlaneMade> PlaneMade;
	/**
	 * The aircraft past the near shape drawn as copies (AS1 of the production lead's battle-scale plan, 22 November:
	 * "instanced middle and far tiers"): one instanced mesh a shape, level and shadow, sent once a frame (SendCopies),
	 * where each aircraft was one mesh of its own, drawn and shadowed on its own every frame. Its far shape out to
	 * AirLight::LightFromM, its light shape (AirLight) past it; within 300 m (450 going out), ridden, or with its bay
	 * open, its own mesh as before, with its near shape, airscrews, bay and strike marks. Each copy is sent with where
	 * it was the frame before, so it is blurred and smoothed as it moves. "-TheaterPlaneCopies=0" draws every aircraft
	 * on its own mesh again; "-TheaterPlaneLightM=" moves the light shape's distance.
	 */
	struct FPlaneCopies
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Copies;
		/** This frame's: the aircraft in each place, where it is, and where it was the frame before. */
		TArray<int32> Keys;
		TArray<FTransform> At;
		TArray<FTransform> Before;
		/** Its mesh carries its airscrews' haze (the row "flyPropSpin"): sorted as ScrewSort. */
		bool bHaze = false;
		/** (the row "flyFarPaint") The numbers its material reads of each copy, how many a place, and whose each place has now:
		 * sent again only where another aircraft takes it. */
		int32 Numbers = 0;
		TArray<float> Own;
		TArray<int32> Sent;
	};
	TMap<FString, FPlaneCopies> PlaneCopies;
	/** The copies' meshes, by shape and level ("<shape>|far", "<shape>|light"; null kept where none can be made); and
	 * the copies' components, kept from the collector. */
	UPROPERTY()
	TMap<FString, TObjectPtr<UStaticMesh>> PlaneStills;
	UPROPERTY()
	TArray<TObjectPtr<UObject>> PlaneKeep;
	/** Aircraft drawn as copies this frame, and in how many meshes (for the picture run's log). */
	int32 CopiesDrawn = 0;
	int32 CopiesMeshes = 0;
	double CopiesLogAt = 0.0;
	/** The mesh of an aircraft's shape (ShapeKey) at a level: its far shape, or its light one (made the first time). */
	UStaticMesh* PlaneStill(const FString& Shape, bool bLight);
	/** The copies under Key (an aircraft's "<shape>|far|shadow", "<shape>|light|plain"; "bomb", "torpedo"): made the
	 * first time, of Mesh on Ink, casting shadows or not, hidden until one is placed. Name: the component's (those on their
	 * mesh's own inks, Ink null, are given one); Numbers: how many go with each copy. */
	FPlaneCopies* CopiesFor(const FString& Key, bool bShadow, UStaticMesh* Mesh, UMaterialInterface* Ink, const TCHAR* Name = nullptr, int32 Numbers = 0);
	/** An aircraft from her own mesh to a copy: her near shape put by, the mesh, its airscrews and her strikes hidden. */
	void OffOwnMesh(int32 Key, UProceduralMeshComponent* Mesh, FPlaneMade& Made);
	/** AS2: the bombs and torpedoes falling, copies of one mesh each (made the first time), not rods laid afresh in the
	 * small things' mesh every frame; and the air clock as last drawn, for each one's place a frame before. */
	/** The row "flyBombLook": the copies of a real bomb or torpedo (Battle/AirBombs.h's Kinds, by its place there), its
	 * fine shape or its lighter one, made the first time and kept in PlaneStills as "bomb|<name>|near" and "|far". Null
	 * for no such kind. */
	FPlaneCopies* BombCopiesOf(int32 Sort, bool bLighter);
	UPROPERTY()
	TObjectPtr<UStaticMesh> BombStill;
	UPROPERTY()
	TObjectPtr<UStaticMesh> TorpedoStill;
	double BombsAirWas = -1.0;
	int32 BombsDrawn = 0;
	int32 BombsDrawnWas = 0;
	FPlaneCopies* BombCopies(bool bTorpedo);
	/** Each copies mesh's places sent: as many as its aircraft this frame, each where it is and where it was. */
	void SendCopies();
	/** The strikes' decals (M_HitMark), one ink a kind of strike; the most strikes kept on one aircraft, and the most
	 * decals laid at once over all the aircraft near the eye. */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> MarkInks;
	// (a machine-gun burst a walking line of 6 to 14 holes since a1acb552's frames: room for some five such on one
	// aircraft, and as many decals over all of them near the eye as about thirty bursts)
	static constexpr int32 MostMarks = 64;
	static constexpr int32 MostMarkDecals = 400;
	int32 MarkDecals = 0;
	/** Strikes kept so far (each one's turn and size are drawn from it and its aircraft's key); the ink looked for once;
	 * the first decal's line written. */
	int32 MarkStrikes = 0;
	bool bMarkInksTried = false;
	bool bMarkLaidLogged = false;
	/** A strike the flight core shows on an aircraft (its Hit): kept on the aircraft it struck, in its own frame. */
	void MarkStrike(const AirShow::Fx& E);
	/** The strikes on each aircraft near the eye (the ridden one, and those within MarkNearM metres) laid as decals on
	 * its skin; taken up again from the others. */
	void DrawMarks(const FVector& EyeAt);
	static constexpr double MarkNearM = 400.0;
	/** (the row "flyHitSkin") The struck aircraft within MarkNearM of the eye, the nearest MostMarkHeld, kept on their own
	 * meshes and off the copies, so that their strikes show on their far shape too (DrawMarks, read by Draw next frame). */
	TSet<int32> MarkHeld;
	static constexpr int32 MostMarkHeld = 16;
	bool bStrikeSkinLogged = false;
	/** Strikes just laid on her skin (Fresh, their places among her marks; Struck: where each struck, and the way out there):
	 * those on her glass moved onto it, and with the row "flyHitSkin" each one's mark laid, bent along what it lies on. */
	void LayFresh(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const TArray<int32>& Fresh, const TArray<TPair<FVector, FVector>>& Struck, bool bSkinMarks);
	/** An aircraft's decals taken up (it has gone far, out of sight, or is made again). */
	void LiftMarks(FPlaneMade& Made);
	/** The aircraft flying that has been struck the most, a cannon shell's tear weighed as three rounds and a heavy
	 * shell's as six (the picture run's strike-marks ride); INDEX_NONE when none has been struck. */
	int32 MostMarked() const;
	/** The aircraft the picture run's strike-marks ride is on (INDEX_NONE when none): a bomber's eye then stands on the
	 * side its strikes are on, and under it when they are mostly underneath (MarksSide). */
	int32 MarksEyeKey = INDEX_NONE;
	/** Which side of an aircraft its strikes mostly lie on: Hand 1 its right, -1 its left; Under true when most face down. */
	void MarksSide(int32 Key, double& Hand, bool& bUnder) const;
	/**
	 * Named aces (Brian's, release 2; the air thread's extra.ace, read into AirShow::Group as AceName, AceKills and
	 * AceBy): his victories painted on his group's lead aircraft (its lowest key), one mark a kill in the victims'
	 * symbols, laid on the model's kill slots as the modeller's rules lay them (Battle/AirTally), from the tally sheet
	 * (Content/Data/Tally) with M_TallyMark, while it is near the eye on its own mesh. Shown, never counted.
	 * "-TheaterAces=0" paints none; "-TheaterAceTest=att:6:GER=6" gives the first fighter group of a side (att or
	 * def) a test ace, for the art director's frames, where the recording has none.
	 */
	void DrawTally(const FVector& EyeAt);
	bool TallyReady();
	void MakeTally(int32 Key, FPlaneMade& Made, UProceduralMeshComponent* Mesh, const AirShow::Group& Ace, const FString& Nation);
	const FAirTallySide* TallyOfShape(const FString& Shape);
	/** Where an ace's record is (the middle of his name and his first row of marks, or of his name and his rudder's
	 * bars, in the world) and the way it faces; false when his aircraft has none of them or no mesh. */
	bool AceMarksAt(int32 Key, FVector& At, FVector& Out);
	/** His name's letters (Content/Data/Tally/name-letters, Tools/name_letters.py) and the German pilots' bars, drawn
	 * with M_TallyMark as his marks are, each part its own ink (its Tin); read once. */
	bool LettersReady();
	bool bLettersTried = false;
	UPROPERTY()
	TObjectPtr<UTexture2D> NameSheet;
	static constexpr double TallyNearM = 250.0;
	/** Each ace's group, and its lead's key (the lowest seen). */
	TMap<int32, int32> AceLead;
	bool bAcesRead = false;
	bool bTallyTried = false;
	/** The sheet's cells, "KILL-GER|dark" to u0, v0, u1, v1; a mark's half width as a share of its slot's radius. */
	TMap<FString, FVector4> TallyCells;
	double TallySpan = 1.25;
	UPROPERTY()
	TObjectPtr<UTexture2D> TallySheet;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> TallyInk;

	// ---- (Release 2) A raid on troops: the army under the raid, drawn (Battle/AirBattleTroops.cpp) -------------------
	/**
	 * The column under a raid on troops (Brian, 24 November 2026: "i want every air battle playable" and "if a bomber
	 * group is bombing troops instead of a factory or town and they get intercepted than i want that playable"). Where the
	 * sky has marks (the flight core's Marks(): place.marks, the pieces the rules placed), each piece stands on the land
	 * under the planes, faced along its road: a vehicle or a gun as its army's model (FMiniatureMesh::Vehicle: the model
	 * the rules name, else the nation's tank, lorry, carrier or field gun; a light flak gun stands as its army's field gun
	 * until one is modelled), a block of men as a few of its nation's riflemen (one figure for each "per" men left in it,
	 * at most TroopsMostFigures). Every piece of one model is a copy of one mesh (CopiesFor, sent with the aircraft's by
	 * SendCopies), and none is drawn past TroopsFarM from the eye. As the core shows each hit (MarkHit) and the views'
	 * words land, a piece wears its state: damaged, a wisp of smoke; burning, a fire; wrecked, its burnt shape and a fire,
	 * a scorch under it; a block of men thinned, and scattered. The column's light flak's streams (MarkGun) go to the
	 * effects kit as every other gun's, and are heard. Drawn only: nothing here decides anything, and where the sky has
	 * no marks none of it runs (each hook returns at once).
	 */
	/** Open: each piece's look made (its meshes built once a model), from the core's column. */
	void OpenTroops();
	/** Draw: each piece within reach placed as a copy on the land; a fire or smoke laid on a piece the state calls for. */
	void DrawTroops(const FVector& EyeAt);
	/** PlayEffects: a hit on a piece (MarkHit), or the column's light flak firing (MarkGun). */
	void PlayTroops(const AirShow::Fx& E);
	/** EndPlay: the column's guns stopped in the kit, the looks let go. */
	void EndTroops();
	/** A piece as drawn: its copies' keys (as it stands, and burnt) and their meshes, and what has been laid on it. */
	struct FTroopLook
	{
		FString Key, BurntKey;
		TWeakObjectPtr<UStaticMesh> Mesh, Burnt;
		bool bMen = false;
		/** What its state has had laid on it in the kit (0 nothing, 1 smoke, 2 a fire), and a block of men scattered. */
		int32 Laid = 0;
		bool bScattered = false;
	};
	TArray<FTroopLook> TroopLooks;
	/** The meshes, by model and look ("troops|<model>|ok" and "troops|<model>|burnt", the model as the game names it,
	 * "Matilda:UK" where it has its nation's paint; "troops|man|<nation>" for a block's riflemen): kept from the collector. */
	UPROPERTY()
	TMap<FString, TObjectPtr<UStaticMesh>> TroopStills;
	/** The column's nation as the kit colours its guns' tracers. */
	FString TroopsNation;
	int32 TroopsDrawn = 0;
	double TroopsLogAt = 0.0;
	static constexpr double TroopsFarM = 12000.0;
	static constexpr int32 TroopsMostFigures = 24;
	// ---- (end of the raid on troops) -------------------------------------------------------------------------------

	/**
	 * The bombers' nose art (release 2; Brian, 25 November 2026 01:30Z: "american only"): each American bomber's painting
	 * on her nose, one of the modeller's 200 (Content/Data/NoseArt, Tools/pack_nose_art.py), on the panels laid on her
	 * model's skin (panels.json; only the B-17 has them), with M_TallyMark over the paint under it, while she is near the
	 * eye on her own mesh. Which painting each wears is Battle/AirNoseArt's (her seat's, where the battle names her group's
	 * corps and the board's place.bombers its seats; else dealt from the battle's seed, about one in five bare; and the
	 * named bomber's, once the battle names her as she falls or falls out of her box). Shown, never counted.
	 * Off unless the Battle rules card's "Bomber nose art" is on (FLandLive's rule "noseArt", off until the Mac and the art
	 * director pass it): "-TheaterAirNoseArt" turns it on for a run, "-TheaterAirNoNoseArt" off, and
	 * "-TheaterRulesFlip=noseArt" clicks the card's switch. Off, nothing past the switch is called.
	 */
	void DrawNoseArt(const FVector& EyeAt);
	bool NoseArtReady();
	/** Her nose art made: true when a painting was read for it (one a frame, so that none stalls a frame). */
	bool MakeNoseArt(int32 Key, FPlaneMade& Made, UProceduralMeshComponent* Mesh, int32 Number);
	/** A painting as a picture, read once (null kept for one that cannot be read). */
	UTexture2D* NoseArtPicture(int32 Number);
	/** Where a bomber's port nose art is (its panel's middle, in the world) and the way it faces, for the close view's
	 * picture of it: only with the nose art on and "-TheaterAirNoseArtEye" given, and only for one wearing a painting. */
	bool NoseArtEye(int32 Key, FVector& At, FVector& Out);
	/** A shape's frame as its points were brought in from its model's file (the file's name, its middle and its size,
	 * AirParts::FShape's Kind, Middle and Fit); false for a shape not made, or one of no file. */
	bool ShapeFrameOf(const FString& Shape, FString& Kind, FVector& Middle, double& Fit) const;
	static constexpr double NoseArtNearM = 300.0;
	bool bNoseArtTried = false;
	int32 NoseArtLogged = 0;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> NoseArtInk;
	/** M_TallyMark itself: each painting's ink is made from it, one step from the material (not from NoseArtInk). */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> NoseArtBase;
	/** The first painting laid in a battle reports how its picture reached its ink (the grey chequer hunt). */
	bool bNoseArtChecked = false;
	UPROPERTY()
	TMap<int32, TObjectPtr<UTexture2D>> NoseArtPictures;
	/** (the row "flyNoseArtSkin", Battle/AirLooks.h) A painting's own pixels (RGBA, rows from the top), read once (none kept
	 * for one that cannot be read), and each panel side painted from it, by the panel's model and side and the painting
	 * (AirLooks::PaintPanel, in the file's frame, metres): laid on a bomber's own ink, never a picture. */
	struct FNoseArtPixels
	{
		int32 Width = 0, Height = 0;
		TArray<uint8> Rgba;
	};
	TMap<int32, FNoseArtPixels> NoseArtPixels;
	TMap<FString, TSharedPtr<AirLooks::Coloured>> NoseArtPainted;
	/** The first painting laid on the skin in a battle reports it, once. */
	bool bNoseArtSkinLogged = false;
	/** One painting's pixels, read once (Width 0 for one that cannot be read). */
	const FNoseArtPixels& NoseArtPixelsOf(int32 Number);
	/** Each cell of a painted panel about this across: about 50 cells over the finer B-17's 0.61 m panel (coarser on a
	 * panel that would need more than AirLooks::PaintMostCells: the B-17's 2.7 m2, 3.4 cm). */
	static constexpr double NoseArtCellM = 0.02;
	/**
	 * The groups' earned colours (release 2; Brian, 25 November 2026 03:27Z: "unique colorings or markings like the
	 * tuskegee airmen"): a group the rules say has earned colours (the board's place.corpsMarks, by its corps: its nation's
	 * scheme of the art director's palette, Content/Data/Air/unit-colours.json, and how far it has earned it) flies a shape
	 * of its own, its model's shapes with the colours laid on (Battle/AirUnitColours: the spinner, then the nose band,
	 * then the tail; the triangles a pattern's edge crosses parted along it), made once for each look on each shape and
	 * kept as the shapes are. Called once from PlaneMesh as an aircraft's mesh is made: the shape it is to wear, Shape
	 * itself for one that has none, and then nothing of it is touched. Off unless the Battle rules card's "Earned colours"
	 * is on (FLandLive's rule "unitColours"): "-TheaterAirUnitColours" turns it on for a run, "-TheaterAirNoUnitColours"
	 * off, "-TheaterRulesFlip=unitColours" clicks the card's switch. Defined in Battle/AirBattleUnitColours.inl (it handles
	 * the scene's own shapes, AirParts::FShape, which only AirBattle.cpp knows); the rest in AirBattleUnitColours.cpp.
	 */
	template <typename TShapes>
	FString UnitColoursShape(int32 Key, UProceduralMeshComponent* Mesh, const FString& Shape, TShapes& Shapes);
	/** The switch, read at the battle's first aircraft made (true when this is that first time, so that the shapes coloured
	 * for an earlier battle are let go), and whether it is on. */
	bool UnitColoursSwitch(bool& bFirst);
	/** The look the aircraft Key wears on a shape of the model Kind (its key, added to the shape's), kept for
	 * UnitColoursLay; false where it wears none. */
	bool UnitColoursFor(int32 Key, const FString& Kind, FString& Look);
	/** A shape's arrays (its points brought in from its file's as the scene does: about Middle, by Fit) with the look
	 * UnitColoursFor found laid on: its points recoloured, its parted triangles' pieces added. bFar: the far shape. False,
	 * and nothing changed, where the shape's points are not its file's. Earned, where asked for (the row "flyB17New"): one a
	 * point, 1 where the colour is the look's, 2 a new corner in her own paint. */
	bool UnitColoursLay(bool bFar, const FVector& Middle, double Fit, TArray<FVector>& Points, TArray<int32>& Triangles, TArray<FVector>& Normals, TArray<FColor>& Colors, TArray<uint8>* Earned = nullptr);
	/** Parachutes, pieces and bombs: one mesh, laid afresh each frame. */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Small;
	/** The day's clouds: one see-through mesh of soft puffs (the effects kit's shape and M_Highlight), turned to the eye
	 * when it has moved enough, and carried by the wind. */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Clouds;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CloudInk;
	TArray<FVector> CloudPoints;
	TArray<FColor> CloudColours;
	/** The clouds drawn from the sheet of cloud shapes (M_Cloud; AirSky::MakeFragments, made once a run): the sheet, its
	 * points' places on it and the sun's way on them (each room's), and whether it is so; else soft discs (M_Highlight).
	 * The shadows' own ink (soft discs always). */
	UPROPERTY()
	TObjectPtr<UTexture2D> CloudSheet;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CloudShadowInk;
	TArray<FVector2D> CloudPlaces, CloudWays, NearCloudPlaces, NearCloudWays;
	bool bCloudShapes = false;
	/** The near clouds (AirSky::Rooms): a small mesh of their own, turned as often as the eye's moves ask, drawn after
	 * the far ones (Clouds), which are turned only when the eye has moved far enough to show. */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> NearClouds;
	TArray<FVector> NearCloudPoints;
	TArray<FColor> NearCloudColours;
	/** The sky's own clock for the log (every 5 s: turns of each room, what painting them cost on the pool's thread
	 * and what sending them cost this one, the slowest frame's share, the turns painted at once (at a cut, or with
	 * -TheaterSkyAtOnce), and the frames a turn was still painting). */
	int32 SkyNearTurns = 0, SkyBothTurns = 0, SkyAtOnce = 0, SkyLate = 0;
	double SkyPaintSeconds = 0.0, SkySendSeconds = 0.0, SkySlowest = 0.0, SkyClockAt = -1.0;
	/** A turn of the clouds being painted aside, on the engine's pool of threads (build 1756: a far turn painted on the
	 * game thread cost the frame 20 to 50 ms). While it runs, it alone touches the rooms, their field (the state's
	 * SkyAside) and the three meshes' points and colours here; DrawSky sends what it painted the frame it is done,
	 * and EndPlay and LaySky wait for it. What it turned, and what painting it cost there. */
	TFuture<void> SkyTurning;
	int32 SkyTurningWhat = 0;
	double SkyTurningSeconds = 0.0;
	/** Where the eye was last frame, on the board, and how far it moved the frame before (a cut: see SkyCut). */
	FVector SkyEyeWas = FVector(0.0, 0.0, -1e9);
	double SkyStepWas = 0.0;
	/** The line between the rooms as last painted (the log's; read once a turn is done). */
	double SkyLine = 0.0;
	/**
	 * A cut: the eye moves more than SkyCut in a frame (metres; a fast chase moves 2.5 m a frame) and more than
	 * SkyCutJump times what it moved the frame before. A glide's eased sweep (the flyover into the strategy view, up to
	 * 100 m a frame) is no cut: on build 1760 it was, and its 170 to 230 frames each painted the sky at once, the
	 * battle's slowest frames.
	 */
	static constexpr double SkyCut = 40.0;
	static constexpr double SkyCutJump = 4.0;
	/** A step past this is a cut whatever the frame before did (a cut straight after a cut; no glide goes 3 km a frame at 45 frames a second or more). */
	static constexpr double SkyCutFar = 3000.0;
	/** How many frames of the eye's step the painters' sweep covers for a turn painted aside (see DrawSky). */
	static constexpr double SkySweep = 8.0;
	/** "-TheaterSkyAtOnce": every turn painted on the game thread, as before round 11 (to time the two). */
	bool bSkyAtOnce = false;
	/** GS6: the clouds turned on the graphics chip (M_CloudTurned; see LaySky): Clouds is then the chip's one mesh, made
	 * once, NearClouds stays empty, and the shadows are painted here, alone. The table's float picture, and the sky's
	 * clock for it (the table's lays, what they sent, the shadows' paints). */
	bool bSkyChip = false;
	UPROPERTY()
	TObjectPtr<UTexture2D> CloudTable;
	int32 SkyLays = 0, SkyShadePaints = 0;
	double SkyLayBytes = 0.0;
	/** tc.Speed.AirSkyOnce and tc.Speed.AirSkyTrim (Battle/AirBattleSkyLean.cpp; both 0 as they come): whether this
	 * M_CloudTurned knows how to paint a puff once ("Twice"), whether the chip's mesh holds one face now and is made in
	 * pieces, how many of its pieces are drawn, and the trim's count for the log. */
	bool bSkyOnceKnown = false, bSkyOnceSaid = false, bSkyOneFace = false, bSkyPieces = false;
	int32 SkyPiecesShown = 0, SkyLeanFrames = 0, SkyLeanBare = 0, SkyLeanRun = 0;
	double SkyLeanBegan = 0.0, SkyLeanSaidAt = 0.0;
	/** As LaySky makes the chip's mesh: true where a switch is on and the mesh was laid here instead. */
	bool SkyLeanOpen(UMaterialInstanceDynamic* Ink);
	/** The chip's mesh laid, again if need be: in pieces or whole, one face or both. */
	void SkyLeanLay(bool bPieces, bool bOneFace, UMaterialInstanceDynamic* Ink);
	/** Each frame once the eye is set: a switch turned, the pieces that hold puffs drawn, none where no puff can show. */
	void SkyLeanStep();
	/** Waits for a turn painted aside, if one is under way, and sends it (bSend). */
	void SkyFinish(bool bSend);
	/** Sends the rooms a turn painted (What, AirSky::Rooms::Sent as a number) to the three meshes, from the points and
	 * colours made for the engine; returns the seconds it took this thread. */
	double SkySend(int32 What);
	/** The rooms' points and colours made for the engine (World's frame, FColor), for a turn painted (What): on the
	 * thread that painted it. */
	void SkyFill(FAirBattleState& S, int32 What);
	/** The clouds' shadows on the sea and the land: a mesh of their own, drawn under every other see-through thing (a
	 * shadow lies on the ground; the ground's fires and smoke, and the air fight, stand in front of it). */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> CloudShadows;
	TArray<FVector> ShadowPoints;
	TArray<FColor> ShadowColours;
	/** The sea and the land under a battle with no stage. */
	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> Ground;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PlaneInk;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PlainInk;
	/** The row "flyPlaneWorn" (Battle/AirLooks.h): PlaneInk's finish with the surface's worn paint on, for the aircraft
	 * drawn on their own meshes; null with the row off. The far copies, the holes and the still blades keep PlaneInk. */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PlaneWornInk;
	/** The ink of an aircraft's own mesh: PlaneWornInk with its row on, else PlaneInk. */
	UMaterialInstanceDynamic* SkinInk() const { return PlaneWornInk ? PlaneWornInk.Get() : PlaneInk.Get(); }
	/** The rows "flyB17Sheen" and "flyMustangMetal" (Battle/AirSheen.h, AIR-SCENE.md item 101): the finer B-17's and the
	 * silver Mustang's own finish on M_AirPaint, carried in their shapes' first texture coordinate. Each ink is her own
	 * mesh's (with flyPlaneWorn's worn paint as SkinInk has it) and her far copies' (without, as PlaneInk); all four null
	 * with their row off, when every aircraft keeps the inks above. */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SheenInk;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SheenCopyInk;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BareInk;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BareCopyInk;
	/** The B-17's sheen and the Mustang's bare metal as read for this run (B17SheenRead, MustangMetalRead; kept for the
	 * run): null with their row off. */
	const AirSheen::Sheen* SheenNow = nullptr;
	const AirSheen::OwnFinish* BareNow = nullptr;
	/** The month (year x 12 + month - 1) from which a Mustang flies in bare metal (her file's "natural metal" scheme,
	 * April 1944; -1 none): with the row on, before it she keeps her olive drab (the campaign's one look aside). */
	int32 BareFromMonth = -1;
	/** The ink for an aircraft's shape (its key, AirParts' ShapeFor): her own mesh's (bCopies false) or her far copies'.
	 * A shape made with the B-17's sheen ("|sheen") takes SheenInk, a MustangBare shape BareInk; every other SkinInk()
	 * or PlaneInk, as before. */
	UMaterialInterface* InkFor(const FString& Shape, bool bCopies) const;
	/** The B-17's glare guard's sun, and the fill's sun (FillSun), on every M_AirPaint ink: the way to the sun as the key
	 * light was just aimed (after HideTheTable and LayDeckShade). Nothing with all three rows off. */
	void SheenSunSet();
	/** The same on these inks alone. */
	void SheenSunOn(const TArray<UMaterialInstanceDynamic*>& Inks);
	/** The row "flySkyFill" (AIR-SCENE.md item 102): every aircraft ink on M_AirPaint with the light of the sky above and
	 * the cloud, sea or ground below on her (AirSheen::FillOf), set by LightTheBattle as the day's light where the eye is
	 * changes; the UnderLight is then dark (its light is in the fill). AirInks lists every M_AirPaint ink made. */
	TArray<UMaterialInstanceDynamic*> AirInks() const;
	void SkyFillSet(double UnderScale);
	/** The fill's numbers for this run (AirSheen::FillTune; -TheaterAirSkyFill=), read with the row. */
	double FillStrength = 1.0, FillSkyShare = 0.10, FillBelowShare = 1.0, FillSunHold = 0.5, FillMirror = 1.0;
	/** The fill last set on the inks (none yet this battle: below 0), and its sky's green last told the log. */
	FLinearColor FillSkyWas = FLinearColor(-1.0f, -1.0f, -1.0f), FillBelowWas = FLinearColor(-1.0f, -1.0f, -1.0f);
	float FillLogged = -1.0f;
	/** The row "flyGlass" (Battle/AirGlass.h, AIR-SCENE.md item 112): the panes' see-through ink, M_AirGlass; null with the
	 * row off or its material missing or older than this build. */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> GlassInk;
	/** What the panes mirror and the sun's glint in them, set by LightTheBattle as the day's light where the eye is changes;
	 * as last set (none yet this battle: below 0), and the glint's strength for this run (-TheaterAirGlassLook=). */
	void GlassLightSet(double UnderScale);
	FLinearColor GlassSkyWas = FLinearColor(-1.0f, -1.0f, -1.0f), GlassBelowWas = FLinearColor(-1.0f, -1.0f, -1.0f), GlassSunWas = FLinearColor(0.0f, 0.0f, 0.0f, -1.0f);
	double GlassGlint = 0.0;
	/** The row "flyB17New" (Battle/AirHull.h, AirBattleHull.inl; AIR-SCENE.md item 120): the new B-17's inks, made as the
	 * battle begins and empty with the row off: her two painted sheets on M_AirHull, the same two for the paint laid over
	 * her on M_AirHullInk, and her glass on M_AirGlass. */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> HullInks;
	/** Her parts' meshes, one set for every one of her, and each one's group in her file (made under the opening's black:
	 * HullReady); and each paint job's mesh, once laid. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> HullMeshes;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> HullInkMeshes;
	TArray<FString> HullNames;
	bool bHullTried = false;
	/** tc.Speed.HullAsked as this battle opened, and whether her sheets are in her inks and her pack read (HullSheets). */
	bool bHullAsked = false, bHullSheets = false;
	/** The paint of each of her shapes (its key in AirParts::Shapes), laid on the painters' threads (HullPaint). */
	TMap<FString, TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>> HullLayings;
	/** What each of her wears of her own, by her key, laid the first time she comes near and kept for the battle. */
	TMap<int32, TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>> HullOwns;
	/** The frame from which the next of them may be made a mesh (0: none has been). */
	uint64 HullOwnFrom = 0;
	/** Those still without, by key, asked anew each frame: her group, over how many coats, how far from the eye she is, and
	 * whether she is yet to come near (HullAhead); and a painted aircraft's shape, whose own is her number (SkinNumber), empty
	 * for a new B-17. HullOwnBegin begins the first of them (AirNearest::Before). */
	struct FHullWant
	{
		int32 Group = -1;
		int32 Under = 0;
		double Away = 0.0;
		bool bAhead = false;
		FString Painted = FString();
	};
	TMap<int32, FHullWant> HullOwnWants;
	/** How many were laid before their bombers came near, and whether the log has said that every one of the raid's is. */
	int32 HullOwnsAhead = 0;
	bool bHullOwnsSaid = false;
	/** Whose sheets each painted aircraft with a number of her own among HullOwns wears (item 138), by her key, and how many of
	 * those were laid before they came near. */
	TMap<int32, TSharedPtr<FSkinSet>> SkinOwns;
	int32 SkinOwnsAhead = 0;
	/** Her two painted sheets and the two under laid paint again for each of AirHullOwn::DirtOf, four a look, as HullInks has
	 * them: no two bombers side by side are as dirty as each other. */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> HullDirts;
	/** The row "flyTornOff" (AIR-SCENE.md item 123): her body's parts as meshes of their own, and after them what each break
	 * shows on what stays and on what goes; where the weight of any of them together is, about her file's origin; and each engine's
	 * soot, by engine and stage, as they are asked for. Empty with the row off. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> HullTornMeshes;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> HullSootMeshes;
	TMap<int32, TSharedPtr<AirHull::FSooting, ESPMode::ThreadSafe>> HullSoots;
	TArray<FVector> HullHearts; // (by the parts in one piece, a bit each)
	TSharedPtr<AirHull::FTearing, ESPMode::ThreadSafe> HullTearing; // (her cutting under way, from the opening until the meshes are made)
	uint64 HullSootFrame = 0;
	/** A wing, her tail or her fuselage falling by itself, drawn in the place of a wreck's piece (AirShow::Thing): what
	 * hangs on Root, how she stood as it parted, where its weight is on her and how far that was from the piece's own place.
	 * Kept while the piece is told of (Drawn: the frame it last was). */
	struct FHullPiece
	{
		TWeakObjectPtr<USceneComponent> Root;
		TArray<TWeakObjectPtr<UStaticMeshComponent>> Hung;
		TArray<TWeakObjectPtr<UProceduralMeshComponent>> Screws;
		TWeakObjectPtr<UStaticMeshComponent> Ink, OwnInk;
		FString Shape;
		int32 Of = 0, Mask = 0;
		FQuat Stood = FQuat::Identity;
		FVector Heart = FVector::ZeroVector, Off = FVector::ZeroVector;
		uint64 Drawn = 0;
	};
	TMap<int32, FHullPiece> HullPieces;
	uint64 HullFrame = 0;
	/** An aircraft that is to be drawn without some of her parts as soon as the paint over her is cut for it (HullMayTear), by
	 * her key: her shape, the parts gone and those gone before, the frame it was first asked for and last, and whether all
	 * that was asked for in that first frame is cut. HullCutMs: the milliseconds this frame has given to meshes of cut paint. */
	struct FHullTear
	{
		FString Shape;
		int32 Gone = 0, Was = 0;
		uint64 From = 0, Asked = 0;
		bool bReady = false;
	};
	TMap<int32, FHullTear> HullTears;
	double HullCutMs = 0.0;
	/** The row "flyRealWreck" (AirBattleWreck.inl): a piece of any aircraft that breaks up (by the flight core's key for it
	 * and the parts of her it is), or what is left of one that has lost a wing or her tail and still falls (-1 less her key);
	 * the cuts they are made from, shared by all that broke the same way, and the shapes being cut; the frame, and how long
	 * its new meshes have taken. */
	struct FWreckPiece
	{
		TWeakObjectPtr<UProceduralMeshComponent> Mesh;
		FString Shape;
		int32 Mask = 0, Kind = 0, Variant = 0;
		double Share = 0.2;
		bool bNear = false, bShadow = false;
		/** (what is left of her, not what fell) */
		bool bRest = false;
		FQuat Stood = FQuat::Identity;
		FTransform From;
		FVector Born = FVector::ZeroVector, Heart = FVector::ZeroVector, Off = FVector::ZeroVector;
		uint64 Drawn = 0;
		/** (one of a painted aircraft drawn close to) Her pack, what is laid on it, the level it is cut from, and her inks as
		 * worn as she was (AirWreck::Ink's order); all empty for one in plain paint. */
		TSharedPtr<const AirHull::FPack, ESPMode::ThreadSafe> Pack;
		TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe> Laid;
		int32 Level = 0;
		TArray<TWeakObjectPtr<UMaterialInterface>> Inks;
		/** (a part of one that has her number on it) Her own number as laid, and whose it is: a cut of its own. */
		TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe> Own;
		int32 Of = -1;
	};
	struct FWreckCut;
	struct FWreckWhole;
	TMap<int32, FWreckPiece> WreckPieces;
	TMap<FString, TSharedPtr<FWreckCut, ESPMode::ThreadSafe>> WreckCuts;
	TMap<FString, TSharedPtr<FWreckWhole, ESPMode::ThreadSafe>> WreckFrom;
	uint64 WreckFrame = 0;
	double WreckMs = 0.0;
	int32 WreckSaid = 0;
	/** What her glass mirrors and the sun's glint in it, as last set (GlassLightSet's, on her own ink). */
	FLinearColor HullSkyWas = FLinearColor(-1.0f, -1.0f, -1.0f), HullBelowWas = FLinearColor(-1.0f, -1.0f, -1.0f), HullSunWas = FLinearColor(0.0f, 0.0f, 0.0f, -1.0f);
	void HullLightSet(double UnderScale);
	/** Painted sheets for any other aircraft (FSkinKind): the battle's types by their names, and their nations' by "Kind:NATION"
	 * as ModelFor names them (null: asked for, and not painted); the paint of each of their shapes laid on them
	 * (AirHullKinds::LaidKey), and whose; what all of that holds; and their glass's one ink. All empty with
	 * State->PlaneSkinsOn off. */
	TMap<FString, TSharedPtr<FSkinKind>> SkinKinds;
	TMap<FString, TSharedPtr<FSkinSet>> SkinSets;
	TMap<FString, TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>> SkinLayings;
	TMap<FString, TSharedPtr<FSkinSet>> SkinLaidOn;
	UPROPERTY()
	TArray<TObjectPtr<UObject>> SkinKept;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SkinPane;
	/** The painted aircraft past 300 m (the row "flyFarPaint"): each nation's inks of a type there, and each shape's meshes by
	 * its paint's key (null: asked for, and not to be had); and what they hold. Empty with State->FarPaintOn off. */
	TMap<FString, TSharedPtr<FFarSet>> FarSets;
	TMap<FString, TSharedPtr<FFarPaint>> FarPaints;
	UPROPERTY()
	TArray<TObjectPtr<UObject>> FarKept;
	/** Whether PlaneInk and PlaneWornInk are themselves M_AirPaint's (the row flySkyFill on: every aircraft is lit
	 * alike), not M_MapSurface's. */
	bool bPlaneInksAir = false;
	/** The aircraft's paint's roughness and specular (PlaneInk's), for what is painted on it. */
	float PaintRoughness = 0.9f;
	float PaintSpecular = 0.15f;
	/** The ground's pictures under a battle with no stage (Battle/AirLand: fields, woods, villages, rivers, the town),
	 * painted on the painters' threads (Battle/AirBands.h) as the battle opens and laid over the plain sheets when done (LayLand). */
	TSharedPtr<FAirLandMade, ESPMode::ThreadSafe> LandMade;
	TFuture<void> LandPainting;
	double LandAsked = 0.0;
	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> LandPictures;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> LandInks;
	/** The home field under the opening's take-off (AirBattleHome.cpp): painted and built on the painters' threads, laid a
	 * piece a frame (the next one's number; -1 all laid), shown with its shot, done with for the battle. */
	TSharedPtr<FAirHomeMade, ESPMode::ThreadSafe> HomeMade;
	TFuture<void> HomePainting;
	int32 HomeLaid = 0;
	bool bHomeShown = false;
	bool bHomeDone = false;
	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> HomePictures;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> HomeInks;
	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> HomeWorks;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> HomeWheels;
	/** The near picture's texels as laid, kept for the craters. */
	TArray<FColor> LandNear;
	/** (Release 2, the row "flySharpTown", AirBattleTown.cpp) The target's own quarter painted four times as fine, 2 m a
	 * point, once the country is laid; laid just over it, and its fires burn house by house on it. Off, none of it is made. */
	TSharedPtr<FAirTownMade, ESPMode::ThreadSafe> TownMade;
	TFuture<void> TownPainting;
	UPROPERTY()
	TObjectPtr<UTexture2D> TownPicture;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> TownInk;
	/** (Release 2, the row "flyGrandTrails", AirBattleVapour.cpp) The high bombers' trails: one mesh of ribbons, laid anew for
	 * the eye each frame on a worker (TrailFrame, begun by TrailsBuild and sent by TrailsShow in the same frame). */
	UPROPERTY()
	TObjectPtr<UTheaterPuffMesh> TrailMesh;
	UPROPERTY()
	TObjectPtr<UTexture2D> TrailSheet;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> TrailInk;
	TSharedPtr<FTheaterPuffFrame, ESPMode::ThreadSafe> TrailFrame;
	UE::Tasks::FTask TrailsBuilding;
	bool bTrailsBuilding = false;
	bool bTrailsDrawn = false; // (the last frame sent had some)
	/** (Release 2, a raid by night, the row flyNight, AirBattleNight.cpp) Its lights: a mesh each for the beams, the fire
	 * bombs, and the soft and hard lights under the clouds and over them, laid anew for the eye each frame on a worker
	 * (begun by NightBuild and sent by NightShow in the same frame), and the few lamps that light what is near them. */
	UPROPERTY()
	TArray<TObjectPtr<UTheaterPuffMesh>> NightMeshes;
	UPROPERTY()
	TArray<TObjectPtr<USpotLightComponent>> NightSpots;
	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> NightPoints;
	TArray<TSharedPtr<FTheaterPuffFrame, ESPMode::ThreadSafe>> NightFrames;
	UE::Tasks::FTask NightLaying;
	bool bNightLaying = false;
	/** A bomb's crater on the near picture where it fell on land (AirLand's Scar), sent with its smaller copies. */
	void ScarLand(double X, double Y, double Kilograms);
	/** What a bomb on land strikes there, for the effects kit's burst: "town", "woods", "water" (a river) or "earth", by the
	 * painted country's own painter; earth where there is none (AirLand::BurstsOn; AIR-SCENE.md item 140). */
	FString BombGround(double X, double Y) const;
	/** An airscrew turning: a see-through disc, its blades a blur (M_Highlight, unlit, by each point's alpha). */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DiscInk;
	/** Turns a second an airscrew's blur is seen to make, a film's: "-TheaterScrewTurns=" tries another. */
	double ScrewTurns = 1.9;
	/** An aircraft's discs shown or not, with its near shape. */
	void ShowDiscs(FPlaneMade& Made, bool bShow);
	/** Which engine each of an aircraft's discs is (FPlaneMade::DiscEngine), from its model's engines across the span. */
	void TakeDiscEngines(FPlaneMade& Made, const AirShow::Shape& Shape);
	/**
	 * The Battle rules card's "Turning airscrews" (rule "flyPropSpin", -TheaterAirPropSpin; Brian, 26 November 2026
	 * 04:00Z, "the b-17 propellers didnt look like they were spinning"): read once a battle, the first time a shape is
	 * asked for, into its state's PropSpinOn. On, every shape is kept under its own key ("|screws"): its far shape (the
	 * copies' and the light shape's, past 300 m) has its blades and its modeller's blur disc taken out, and the copies
	 * draw each airscrew as an even haze (M_ScrewHaze, ScrewHaze; without it the far shape keeps its blades as before);
	 * the near discs trail a stronger smear. Off: nothing
	 * is read, made or drawn otherwise.
	 */
	bool PropSpinOn();
	/**
	 * The Battle rules card's "Far airscrews a faint blur" (rule "flyPropBlur", -TheaterAirPropBlur; Brian, 27 November
	 * 2026 01:23:16Z, "yeah the far propellers don't move and dont look good", his picture each far B-17's airscrew a
	 * solid disc with a yellow rim): read once a battle, with PropSpinOn, into its state's PropBlurOn. On, every shape is
	 * kept under its own key ("|blur"): its far shape loses its blades and its modeller's blur disc as PropSpinOn's does,
	 * and the copies draw each airscrew as a faint grey disc in their place (AirScrew's MakeBlurDisc, on ScrewHaze;
	 * without it the far shape stays as before); close to, the blades' painted marks go with the blades and the tips'
	 * paint is a faint arc on the turning disc. Either row on, the far machinery of "flyPropSpin" runs (ScrewHazeInk,
	 * FarScrews, a feathered bomber's own mesh, ResortScrews); the near smear stays "flyPropSpin"'s alone. Off: nothing
	 * is read, made or drawn otherwise.
	 */
	bool PropBlurOn();
	/**
	 * The Battle rules card's "Airscrews a soft blur close to" (FLandLive's rule "flyPropSoft", the aircraft's looks of 11
	 * December 2026, Battle/AirLooks.h), read once a battle with PropSpinOn into its state's PropSoftOn (needs DiscInk).
	 * On, every shape is kept under a key of its own ("|soft"): close to, each airscrew is AirLooks::MakeSoftDisc, a
	 * see-through grey blur with faint arcs behind its blades, in place of DiscOf's disc or "flyPropSpin"'s near-black
	 * smear; and a shape whose airscrews are not turned (near: not found; far: not taken out) loses its modeller's blur
	 * disc all the same (AirParts::TakeBlurOnly), so that no airscrew is ever a solid disc. Off: as before, to the byte.
	 */
	bool PropSoftOn();
	/**
	 * The Battle rules card's "Close airscrews as film shows them" (FLandLive's rule "flyPropFilm", Brian's pass 2 item 3
	 * of 15 December 2026, Battle/AirLooks.h), read once a battle into its state's PropFilmOn (needs DiscInk). On, each
	 * near airscrew's disc is AirLooks::MakeFilmDisc in place of flyPropSoft's, DiscOf's or flyPropSpin's (and flyPropBlur's
	 * tip arcs): a see-through veil as dark as its blades cover the ring, three soft sweeps turning in it, its tips' paint
	 * a ring, no edge anywhere; and a stopped, feathered engine's still blades are AirLooks::MakeFeathered, their tips in
	 * their paint. The shapes and the far copies are untouched. Off: as before, to the byte.
	 */
	bool PropFilmOn();
	/**
	 * The Battle rules card's "Running airscrews seen over bright cloud" (FLandLive's rule "flyPropOverCloud", pass 3 of
	 * 15 December 2026, Battle/AirLooks.h), read once a battle into its state's PropCloudOn (needs DiscInk). On, the near
	 * film disc ("flyPropFilm") is AirLooks::MakeCloudDisc and the far copies' faint disc ("flyPropBlur") is
	 * AirLooks::MakeCloudBlurDisc: the same shapes, each taking a larger share of the light behind it in the blades' own
	 * dark grey, so that it reads over a bright cloud deck (which sits on the tone curve's shoulder) as film shows it,
	 * and never as a plate over sky or sea. Off: as before, to the byte.
	 */
	bool PropCloudOn();
	/** The far airscrews' haze (M_ScrewHaze: M_Highlight's look, usable on the copies), made when the row is first read on;
	 * null where the content has none (the far shapes then keep their blades, as with the row off; the near smear stays). */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ScrewHaze;
	/** The haze's ink while the row (or "flyPropBlur") is on this battle, else null. */
	UMaterialInterface* ScrewHazeInk() const;
	/** The airscrews' see-through sort against the clouds, as the air fight's effects (AirFxMesh): 0 seen from over the
	 * clouds' base, -30 from under it, behind every cloud between. */
	int32 ScrewSort() const { return SkyOrder == 2 ? -30 : 0; }
	/** Every disc and haze sorted again as SkyOrder turns (row on). */
	void ResortScrews();
	/** An aircraft past its near shape on its own mesh, the row on (copies off, or an engine stopped and feathered): each
	 * running airscrew's haze (section 5) and each feathered one's still blades (section 6), shown while bFar. */
	void FarScrews(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const AirShow::PlaneOut& P, bool bFar);
	/** Each formation's engines, by group, and the kind of loop each was chosen as (B-17, fourEngined, ...). */
	UPROPERTY()
	TMap<int32, TObjectPtr<UAudioComponent>> Engines;
	/** (Row "deepsound".) The loops of what burns: the ships, by their numbers, and the cities, by their first fire's. */
	UPROPERTY()
	TMap<int32, TObjectPtr<UAudioComponent>> ShipFireLoops;
	UPROPERTY()
	TMap<int32, TObjectPtr<UAudioComponent>> CityFireLoops;
	/** (Row "shipalarm".) What a ship is sounding: moved with her, Along metres ahead of amidships, at its own Volume. */
	struct FAboard { TWeakObjectPtr<UAudioComponent> Player; int32 Ship; double Along; float Volume; bool bHull; };
	TArray<FAboard> Aboard;
	TMap<int32, FName> EngineKind;
	/** The mix's distance families, by name (mix.json distance). */
	UPROPERTY()
	TMap<FName, TObjectPtr<USoundAttenuation>> Families;
	UPROPERTY()
	TMap<FName, TObjectPtr<USoundBase>> Sounds;
	/** (release 2, the crew radio: the row flyCrewRadio) The crews' recorded lines loaded so far, by take (RadioOf), the
	 * takes not in /Game/Campaign/Sounds/Radio (said once each in the log), and the line being said now, unplaced at the
	 * eye (one at a time: AirRadio's director lets one man speak at once). Empty with the row off. */
	UPROPERTY()
	TMap<FName, TObjectPtr<USoundBase>> RadioTakes;
	TSet<FName> RadioMissing;
	TWeakObjectPtr<UAudioComponent> RadioVoice;
	/** (release 2, the crew radio) The listening run, for the builder to hear the game as it plays: with
	 * "-TheaterAirRadioListenFrom=600 -TheaterAirRadioListenTill=830 -TheaterAirRadioListenDir=<folder>" the eye flies
	 * with the first box's run lead from 20 air seconds before the first time, the game's whole sound is recorded from
	 * the first air time to the second into <folder>/crew-radio-<battle>.wav, each line said is logged, and the game
	 * quits. Air seconds, so the same stretch of the battle at any pace. Without the switches, nothing. */
	double ListenFrom = -1.0, ListenTill = -1.0;
	FString ListenFolder;
	bool bListening = false, bListenDone = false;

	FString PendingReplay;
	double UnitsPerMetre = 100.0;
	double RealT = 0.0;          // real seconds since the scene opened
	bool bBegun = false;
	bool bOwnInput = false;
	// The strategy camera: what it looks at (board metres), how far, which way.
	FVector LookAt = FVector::ZeroVector;
	/** Where the crowd it follows was last frame: the look is carried with it, and only a jump to another crowd eased. */
	FVector LookWanted = FVector::ZeroVector;
	// (from 2,600 m the aircraft were specks: the art director's note on the first Mac run; from 1,100 m still specks in
	// the strategy pictures, a B-17 50 pixels across, the art director on 2b177386's frames, 22 November 04:16Z)
	double Distance = 800.0, Yaw = 200.0, Pitch = -12.0;
	/** The aircraft the strategy camera's crowd is held on (AirDesk::CrowdOf); -1 none yet. */
	int FocusAnchor = -1;
	/** The strategy view as last framed (for the picture run's log): how far off, the crowd's middle span (metres; 0
	 * none found) and its groups. */
	double StrategyAway = 0.0, StrategySpan = 0.0;
	int32 StrategyGroups = 0;
	bool bLookSet = false;
	/** The close view: the eye's place and facing, and the ridden aircraft's way eased (what the eye trails along). */
	FVector CloseEye = FVector::ZeroVector;
	FRotator CloseFacing = FRotator::ZeroRotator;
	FVector CloseAhead = FVector::ZeroVector;
	/**
	 * The fuel balls of the last 2 s on the air clock (an aircraft's crash, an oil tank going up), for the camera rules'
	 * 13 (the art director, 22 November 08:08Z): no shot places or holds its lens within twice a ball's width in its
	 * first 2 s on screen; nearer than that, the shot is cut on its flash. At: the ball (world); Reach: twice its width
	 * (world units); Born: the air clock when it went up. Laid in PlayEffects, read in AimEye, dropped after 2 s.
	 */
	struct FFuelBallNear
	{
		FVector At = FVector::ZeroVector;
		double Reach = 0.0;
		double Born = 0.0;
	};
	TArray<FFuelBallNear> BallsNear;
	/** The eye's cuts for rule 13 this battle (for its log line); whether the close view's eye stood off a ball last
	 * frame (with no aircraft clear to cut to). */
	int32 BallCuts = 0;
	bool bCloseOffBall = false;
	/** A fuel ball of AcrossMetres goes up at At (world): kept for rule 13. */
	void NoteFuelBall(const FVector& At, double AcrossMetres);
	/** An aircraft, or a piece of one, that came down at At (world): what goes up there and the fire she lies in, out of the
	 * filmed smoke (AIR-SCENE.md item 191). Struck: what is there, BombGround's word. False, and nothing drawn, where the kit has
	 * none of it: the caller draws it as before. */
	bool WreckBurns(FBattleEffects* Kit, double Now, const AirShow::Fx& E, const FVector& At, const FString& Struck);
	/** How far inside a living fuel ball's reach the world point At is (world units; 0 or less: clear), its reach
	 * widened by Extra (world units). */
	double IntoFuelBall(const FVector& At, double Extra = 0.0) const;
	/** The first ship to go down, and the ship the overview frames for "the ships" picture (-1: none). */
	int32 FirstSunk = -1;
	int32 ShipsLook = -1;
	/** "The ships" picture's eye in harbour, chosen once for the ship it looks at (ShipsEyeFor) and held to its end. */
	int32 ShipsEyeFor = -1;
	double ShipsEyeAway = 1600.0, ShipsEyeDown = -24.0, ShipsEyeHeading = 0.0;
	/** r.ScreenPercentage as the campaign had it, while "-TheaterAirSize=" holds its own (EndPlay puts it back); -1 none. */
	float KeptScreenPercent = -1.0f;
	/** Falls a kit is shedding debris for (burning or spinning), and the kit; blow-ups whose blast the kit's AirFall
	 * drew. */
	TMap<int32, FBattleEffects*> FallsOn;
	TSet<int32> BlastsTaken;
	/** Which kit each running gun and trail is in: chosen where it starts, a trail carried into the other kit as it
	 * passes the clouds' base (its kind and span kept to start it there). */
	/** A lit trail: the kit it is in, its kind and span, and when its kind began (on the air clock), so that passing
	 * from one kit to the other it carries on at its full look. From: the kit it was handed over by, if it was. */
	struct FTrailOn { FBattleEffects* Kit = nullptr; FString Kind; float Span = 0.0f; double KindT = 0.0; FBattleEffects* From = nullptr; };
	TMap<int32, FTrailOn> TrailKits;
	/** Smoke passing the clouds' base goes on in the other kit as one line (FBattleEffects::TrailTake); "-TheaterAirOldTrailEnds":
	 * stopped in the one and started in the other, as before (false: do that). On.Kit says which has it now. Logged
	 * once a battle, the first that passes. */
	bool HandTrail(FTrailOn& On, FBattleEffects& To, double Now, int32 Key, const FVector& At, const FVector& Velocity);
	int32 TrailsHanded = 0;
	TMap<int32, FBattleEffects*> GunKits;
	/** Each aircraft's nation (by its key), for its tracers' colour. */
	TMap<int32, FString> GunNations;
	/** The row "flyGunsTurn": how far each gun's muzzle, turned, is from where it was modelled, by the gun's key, as last drawn
	 * (engine units, in the world): its tracers are drawn from there. Empty with the row off. */
	TMap<int32, FVector> GunSwung;
	/** A near aircraft's guns turned to their fire (section 9 on, and her turrets' panes in section 7), drawn again only when
	 * they have moved. */
	void TurnGuns(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const AirShow::PlaneOut& P, const FQuat& Attitude);
	/** Each ship's name (else her class), by her key, and the battleships and carriers (the guns-fire-back picture's
	 * ship and its log line). */
	TMap<int32, FString> ShipNames;
	TSet<int32> CapitalShips;
	// The sounds' own clocks.
	TMap<int32, double> GunHeardAt;  // a gun's last burst heard, real seconds
	TMultiMap<int32, TWeakObjectPtr<UAudioComponent>> GunTakes;  // the bursts a gun has playing, cut when it stops
	TMap<int32, double> PassHeardAt; // a fighter group's last pass heard
	double FlakHeardAt = -10.0, FlakGunsAt = 0.0;
	double ShipGunHeardAt = -10.0; // a ship's heavy gun's last boom heard
	/** The bombs landing heard (BombHit): when the last stick take began and how far off it was, and the last crump. */
	double StickHeardAt = -10.0, StickHeardMetres = 0.0, CrumpHeardAt = -10.0;
	struct FLater { double At; FName Name; FVector Where; FName Family; float Volume; float Cut; float From; double BigWithin = 0.0; };
	TArray<FLater> Later;
	TSet<FName> SoundsMissing;
	// The sound director's release 2 air sound (Brian, 21 November 16:20Z: "lets work on the sound effects more",
	// "when you behind the plane view make it louder and more intense", "when ever there is gun fire make sure the
	// sound of the guns happens").
	/** The whole battle's level now, as a gain: mix.json air.closeView.masterDb in the close view, else
	 * air.masterDbByCameraDistance by the eye's distance from the fight. Every take is laid on at it. */
	float MasterGain = 1.0f;
	/** The ridden aircraft's own engines, unplaced at the eye (air.closeView.bed), and which aircraft they are. */
	UPROPERTY()
	TObjectPtr<UAudioComponent> OwnEngine;
	int32 OwnEngineFor = -1;
	/** The far air bed (beds.list's air row, air_battle_far_loop), unplaced, by the fight's share (air.intensity). */
	UPROPERTY()
	TObjectPtr<UAudioComponent> AirBed;
	double AirIntensity = 0.0;
	/** Rounds passing the eye (air.roundsPassing): each firing aircraft's next crack due, real seconds (one aircraft's
	 * converging guns crack as one), and when each crack take last began (never again inside air.sameTakeGap). */
	TMap<int32, double> CrackHeardAt;
	TMap<FName, double> TakeStartedAt;
	/** A fighter's fixed guns of one kind are heard as one take (PlayEffects' wing key), and so are a gunner's mount's
	 * guns (its mount key): each gun's wing or mount, and how many of its guns still fire, so its take is cut only when
	 * the last of them stops. */
	TMap<int32, int32> WingOf;
	TMap<int32, int32> WingLive;
	/** The master limiter at buses.master.limiterCeilingDb while the scene is up (taken off in EndPlay). */
	UPROPERTY()
	TObjectPtr<class USoundEffectSubmixPreset> Limiter;
	/** The guns' tally, logged every 20 s: bursts begun, takes laid on, takes that could not play. The Mac run's log
	 * shows every gun seen firing was heard. */
	int32 GunBursts = 0, GunTakesLaid = 0, GunTakesLost = 0, GunTakesFar = 0, CracksHeard = 0;
	double GunTallyAt = 20.0;
	/** A take unplaced at the eye (the ridden aircraft's own guns and engines): heard at Volume whatever the
	 * distance rules, and never the one the engine's voice limit drops. */
	UAudioComponent* SoundAtEye(const TCHAR* Name, float Volume, float Cut = 0.0f, bool bLoop = false, float Priority = 4.0f);
	/** Makes a take's sound, gives it its voice priority (0: the recording's own), and only then begins it: Play hands the
	 * priority to the engine, so one set after it reaches nothing. At *Where by its distance family, or unplaced at the
	 * eye when Where is null. Null when the recording is missing, or Where is past its family's silent distance. */
	UAudioComponent* Lay(USoundBase* Played, const FVector* Where, USoundAttenuation* Family, float Volume, float From, float Priority, float PitchBy = 1.0f, bool bAutoDestroy = true);
	/** The level of the whole battle for this frame (MasterGain), the ridden aircraft's engines and the far bed. */
	void AirLevels(double Real);
	/** Big moments (mix.json big, air.bigDuck): a plane going down near the eye, a flak burst within 20 m, a stick of
	 * bombs within 120 m plays at its full level and the rest dips for a moment (attack, hold, release), each layer by
	 * its big.duckDb. DuckFrom: real seconds the latest began (-1 none); DuckLevel 0 to 1, now. */
	double DuckFrom = -1.0, DuckLevel = 0.0;
	float DuckBedGain = 1.0f, DuckLoopsGain = 1.0f, DuckCloseGain = 1.0f;
	double DuckMusicDb = 0.0;
	/** Whether a take laid at Where is a big moment (and so dips the rest, and is not dipped itself). */
	bool BigMoment(const TCHAR* Name, const FVector& Where);
	/** The most engines each formation has flown with (air.engineLost: its drone thins as they go). */
	TMap<int32, int32> GroupEnginesMost;
	/** Rounds striking a plane (air.roundsHit): the last heard, real seconds. */
	double HitHeardAt = -1.0;
	/** The battle's end (mix.json music.end): the battle's sounds come down under the stinger. */
	float EndGain = 1.0f;
	/** The battle's music as this scene drives it (mix.json music; ACampaignGameMode::BeginBattleScore): begun, first
	 * contact passed, the stinger asked for; the level it is making for and the level now, in dB under the setting. */
	bool bScoreBegun = false, bScoreContact = false, bScoreEnded = false;
	double ScoreWantDb = 0.0, ScoreShownDb = 0.0, ScoreRampDbPerS = 10.0, LullSince = -1.0;
	void BattleScore(double Real);
	/** (Release 2, rows "layeredscore" and "battleair".) The battle's layered music, in place of the pieces above, and its
	 * background; null with both off. FlakHeat: how thick the bursts have been these last seconds, FlakTold how many the
	 * show has made so far; StreamWhole: the most bombers seen in formation. */
	TSharedPtr<class FBattleSoundtrack> Soundtrack;
	double FlakHeat = 0.0;
	int32 FlakTold = 0, StreamWhole = 0;
	void PlaySoundtrack(double Real);
	/** An aircraft's own engine loop by its model (mix.json air.loops), its kind's when its own is not in the game. */
	FString EngineLoop(const FString& Model);
	/** The sound director's mix (Content/Data/Sound/mix.json). */
	TSharedPtr<FJsonObject> Mix;
	/** A blast's torn flame, streaming on with the wreck for a moment. */
	struct FTorn { int32 Key = 0; FVector At = FVector::ZeroVector; FVector Velocity = FVector::ZeroVector; double Until = 0.0; FBattleEffects* Kit = nullptr; };
	TArray<FTorn> Torn;
	int32 TornNext = 0;
	/** The next bomb burst's id for the kit's BombStick (AirParts::BombBurst): one stick a bomb, its id free the frame after. */
	int32 BombNext = 0;

	// What the table had before the battle took its place, put back by Finish: its lamps, its haze, its own tick and
	// its pieces (the pre-check, 06:08Z).
	struct FKeptLamp { TWeakObjectPtr<UDirectionalLightComponent> Lamp; FRotator Rotation; float Intensity = 0.0f; FLinearColor Colour; float Temperature = 0.0f; float SourceAngle = 0.0f; FLinearColor SunDisc = FLinearColor::White; bool bAirByHeight = false; TWeakObjectPtr<UMaterialInterface> LightFunction; float LightFunctionFade = 0.0f, LightFunctionDisabled = 0.0f; };
	struct FKeptSky { TWeakObjectPtr<USkyLightComponent> Sky; float Intensity = 0.0f; FLinearColor Colour; bool bLowerBlack = false; FLinearColor LowerColour = FLinearColor::Black; };
	struct FKeptHaze { TWeakObjectPtr<UExponentialHeightFogComponent> Haze; float Start = 0.0f, Density = 0.0f, Falloff = 0.0f, MostOpacity = 0.0f; FLinearColor Colour; };
	TArray<FKeptLamp> KeptLamps;
	TArray<FKeptSky> KeptSkies;
	TArray<FKeptHaze> KeptHazes;
	TArray<TWeakObjectPtr<ACampaignEnvironment>> KeptRooms;
	TArray<TWeakObjectPtr<AActor>> KeptPieces;
	TWeakObjectPtr<ACampaignMapActor> Table;
	TWeakObjectPtr<UDirectionalLightComponent> BattleKey;
	bool bTableHidden = false;

	// The picture run (-TheaterAirBattleShots).
	FString ShotFolder;
	/** bOther: a ride picture that rides the other side's aircraft (the art director on the Bremen film, build 1778:
	 * both rides fell on a Mustang and the German fighters were small in every frame). bChase: one in the chase view,
	 * taken as he would take it (his first fighter squadron ridden, then one step along it), its plate in the picture.
	 * bGuns: "the guns fire back", timed from the first attack run on a ship (GunsRealT). */
	struct FShot { FString Name; double At; bool bClose; bool bShips; bool bTaken; bool bOther = false; bool bChase = false; bool bGuns = false; bool bMarks = false; bool bScrew = false; bool bChutes = false; bool bAce = false; bool bDies = false; };
	TArray<FShot> Shots;
	double MetRealT = -1.0, ShipRealT = -1.0;
	int32 ShotsTaken = 0;
	double QuitAt = -1.0, CloseOffAt = -1.0, CardShotAt = -1.0, ShipsLookOffAt = -1.0;
	/** The first attack run on a ship: when her light guns were first laid on an attacker within GunsReach of her
	 * (real seconds; -1 not yet), the ship and that aircraft. GunsLook: the ship the overview frames for the picture
	 * (-1 none), seen side-on to the line from her to him (its way chosen once, GunsEyeFor, and held); GunsPlane: where
	 * he is, or was last seen. */
	static constexpr double GunsReach = 1600.0;
	double GunsRealT = -1.0, GunsLookOffAt = -1.0;
	int32 GunsShip = -1, GunsOn = -1, GunsLook = -1, GunsEyeFor = -1;
	FVector GunsPlane = FVector::ZeroVector;
	double GunsEyeHeading = 0.0;
	/** The dead-engine picture's ride (the art director on a1acb552's frames, item 8: "windmilling airscrews and
	 * parachutes: the picture run needs a shot of each"): the aircraft, and the side its dead engine is on (1 its right,
	 * -1 its left), the bomber's eye on that side. */
	int32 ScrewEyeKey = INDEX_NONE;
	double ScrewEyeHand = 1.0;
	/** The picture of an engine dying (Brian, 23 December 2026: "i want it to feel like a movie and realistic with
	 * engines being show out an bombers being slowed"; AIR-SCENE.md item 122, Battle/AirDiesShot.h): the real time the
	 * eye went to the bomber found (FAirBattleState::DiesOf; -1 none yet); her key and the side of her dead engine
	 * while the ride's eye is hers; whether her picture is taken this tick; and the real seconds no other picture may
	 * be due in for the eye to go to her. */
	double DiesRealT = -1.0;
	int32 DiesEyeKey = INDEX_NONE;
	double DiesEyeHand = 1.0;
	bool bDiesTake = false;
	static constexpr double DiesClear = 8.0;
	/** The ace's close picture's ride (the art director, 18:31Z 22 November: "one close frame and one chase-view frame"):
	 * the eye 8 m off his marks, square to them; INDEX_NONE for the chase picture, the fighter's own eye behind him. */
	int32 AceEyeKey = INDEX_NONE;
	/** The parachutes picture: when three or more open canopies first hung within 1.5 km of each other (real seconds;
	 * -1 not yet), where; and whether the overview is on them now (ChutesLook), until ChutesLookOffAt. */
	double ChutesRealT = -1.0, ChutesLookOffAt = -1.0;
	FVector ChutesWorld = FVector::ZeroVector;
	bool bChutesLook = false;
	/** Real seconds a ride picture's ride is held after it ("-TheaterAirBattleRideHold=40", 0.5 to 300; a film stays
	 * behind the fighter through the fight). */
	double RideHold = 0.5;
	/** The close view rides the other side's aircraft, not his own (a picture run's ride picture with bOther). */
	bool bRideOther = false;
	bool bCardShot = false;

	bool Open(const FString& Why);
	void Raise();
	void LayGround();
	/** The ground's pictures begun on the painters' threads (LayGround, no stage). */
	void PaintLand();
	/** The pictures, painted, laid as sheets over the plain ones: the finest round the aim, each coarser one round that,
	 * the plain colour of the far picture's edge out to the sea sheet's rim. */
	void LayLand();
	/** The day's clouds laid round the target (AirSky) and their mesh made; once they are drawn, the deck handed to the
	 * flight core (where falls begun above it pass out of sight). */
	void LaySky();
	/** The clouds moved with the wind and, when the eye has moved enough, turned to it again; the see-through things
	 * put in order for the eye (over the clouds or under them). */
	void DrawSky();
	/** The sky's deep blue looking up (LayZenith, ZenithAt). */
	void LayZenith();
	void ZenithAt(const FVector& EyeWorld);
	/** Light added to the sky above 12 degrees, deepest blue at the zenith, on a bowl round the eye drawn behind every
	 * other see-through thing (M_Glow): high up, under little air, the engine's sky looking up went near black through
	 * the battle's grade (the art director on the Bremen film, build 1778: luma 29; her mark a deep blue at 90 to 110;
	 * on build 1780, at 0.3 from 25 degrees: 43 to 50, a dusk). Its strength grows with the eye's height above the
	 * low haze, none below 1,000 m and all of it at 7,500 m. "-TheaterZenith=1.3,12" tries another strength and lowest
	 * angle (0 turns it off). */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Zenith;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ZenithInk;
	double ZenithStrength = 6.0, ZenithFrom = 12.0, ZenithShown = -1.0;
	/** The haze band over the horizon (LayHazeBand, HazeBandAt). */
	void LayHazeBand();
	void HazeBandAt(const FVector& EyeWorld);
	/** The day's light where the eye is (AirSky::LightOf: under a deck, the sun dimmed by its cover and the sky's light
	 * greyer), as shares of a clear day's the lamps are lit to in LightTheBattle. */
	void WeatherAt(const FVector& EyeWorld);
	double WeatherSun = 1.0, WeatherSky = 1.0;
	/** The key's temperature: the table's 4,900 K over a stage, white over land with no stage (LightTheBattle). */
	float KeyWarmth = 4900.0f;
	/** The light thrown up from under the eye (the sky light's lower half): the sunlit cloud tops when the eye is over
	 * them, so the bombers' bellies are not black over a bright deck (the art director, round 18d); the dark sea or
	 * ground under the cloud. WeatherAt sets it; SkyLowerOnce gives the first eye's to the sky light, once a raid (each
	 * capture held the Mac's draw thread 0.65 to 0.9 s), and after that the UnderLight alone follows it;
	 * "-TheaterAirSkyRecapture" has LightTheBattle give it to the sky light whenever it has moved, as before. */
	double WeatherBounce = 0.0, BounceShown = -1.0;
	/** The light thrown up on the aircraft alone (their lighting channel 1, no other thing's): a shadowless lamp shining
	 * straight up, as bright and as coloured as what lies under the eye, the sunlit deck or the dark sea, by
	 * WeatherBounce. The sky light's lower half did not reach them on the Mac: Bremen 09's B-17 wing 20 to 26 over a
	 * deck of 227, where a bright deck lifts the undersides to about 80 to 110 and the dark sea leaves them at 40 to
	 * 60 (the art director on a1acb552's frames, 22 November 08:13Z). Made in LightTheBattle, taken down with the
	 * battle; "-TheaterUnderLight=1" scales it, 0 none. */
	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> UnderLight;
	/** The UnderLight's strength last told the log (-1 none yet this battle). */
	float UnderLogged = -1.0f;
	/** The sky behind the smoke last sent to the air kit and the ground kit (Effects->SetSky; none yet: below 0). */
	FLinearColor SmokeSkySent = FLinearColor(-1.0f, -1.0f, -1.0f), GroundSkySent = FLinearColor(-1.0f, -1.0f, -1.0f);
	/** The deck's shade on all under it (AirSky::ShadeOf), the key light's light function M_DeckShade: under a deck
	 * the key keeps its whole strength, the shade taking the sun away point by point (the art director, 22:37Z). */
	void LayDeckShade();
	/** The picture that light function reads, of a shade. */
	static UTexture2D* DeckShadePicture(const AirSky::DeckShade& Shade);
	/** The dark film look (the row "flyFilmLook", Battle/AirFilmLook.h) over the battles' own grade on the eye's lens. */
	void FilmLook(struct FPostProcessSettings& Lens) const;
	/** The home field under the opening's take-off (the row "flyHomeField", AirBattleHome.cpp): the sun let through the
	 * deck to it as the flyover begins; each frame its painting asked for, its pieces laid out of sight, shown with the
	 * shot and taken away after the glide (HomeStep); its other fighters given to Draw (HomeDrawn). */
	void HomeSun();
	void HomeStep();
	void HomeAsk();
	bool HomeLay(int32 Piece);
	void HomeGone();
	double HomeInto() const;
	/** It is being painted or laid: the target's shot waits for it a while (AirDesk::Flyover::Clock). */
	bool HomeMaking() const { return !bHomeDone && HomeMade.IsValid() && (HomePainting.IsValid() || HomeLaid >= 0); }
	void HomeFighters(double Into, std::vector<AirShow::PlaneOut>& Out) const;
	void HomeDrawn(std::vector<AirShow::PlaneOut>& Out) const;
	/** The deck carried on past the drawn tiles to the horizon as one smooth sheet (the art director, 22:37Z: the far
	 * deck melting into a smooth pale sheet; under an overcast no bright band under its far edge): pale from over it,
	 * the base's grey from under it. */
	void LayDeckSheet();
	void DeckSheetAt(const FVector& EyeWorld);
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> DeckSheet;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DeckSheetInk;
	/** The same hills and gaps as the drawn tiles have, on that sheet from where the tiles end out to 80 km (AIR-SCENE.md
	 * item 198): two flat rings round the eye, the cloud and the sun on it, each with a picture of the whole laid square
	 * that repeats as the square does (AirSky::FarTopsOf). Painted aside once a battle (AskDeckTops), laid when it is done
	 * (LayDeckTops), and moved with the eye 60 m at a time, the picture staying where it is over the ground (DeckTopsAt). */
	void AskDeckTops();
	void LayDeckTops();
	void DeckTopsAt(const FVector& EyeWorld, double Over);
	TSharedPtr<FAirDeckTops, ESPMode::ThreadSafe> DeckTopsMade;
	TFuture<void> DeckTopsPainting;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> DeckTops[2];
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DeckTopsInk[2];
	UPROPERTY()
	TObjectPtr<UTexture2D> DeckTopsSheet[2];
	FVector2D DeckTopsAt60 = FVector2D(1.0e12, 1.0e12);
	double DeckTopsShown = -1.0;
	/** A clear day's thin cirrus 8 to 10 km up, in streaks along the wind aloft, and the odd grey rain shaft under a
	 * heavy day's biggest clouds (the art director, 22:37Z: the kinds of day differ in character). */
	void LayCirrus();
	void LayRainShafts();
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Cirrus;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CirrusInk;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> RainShafts;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> RainInk;
	double DeckSheetZ = 0.0, DeckSheetShown = -2.0;
	UPROPERTY()
	TObjectPtr<UTexture2D> DeckShadeSheet;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DeckShadeInk;
	bool bDeckShade = false;
	/**
	 * A band of haze standing round the eye between it and the sea's far edge, over the line where the edge meets the
	 * sky, drawn behind every other see-through thing (M_Highlight, the haze's own colour, the height fog over it as
	 * over the sea behind it): high up the sea's flat sheet ends short of the round world's horizon, and from bomber
	 * height its far edge showed as a hard straight line across the sky's foot, the hazed sea below it lighter than
	 * the thin-aired sky above (the art director on build 1778's Bremen 01: the haze should swallow the horizon). It
	 * comes in from none below the edge to all of it just over it and thins away 7 degrees up: the pale band low on the
	 * horizon of the trade-cumulus brief (item 3), now that the haze lies over the sky at a third (BattleLook's
	 * AirSkyBegin). It is none with the eye under HazeBandFrom metres, all of it over HazeBandFull (by default all of
	 * it at any height). "-TheaterHazeBand=1,0,1" tries another strength (the colour's brightness against the haze's;
	 * 0 turns it off) and heights.
	 */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> HazeBand;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> HazeBandInk;
	double HazeBandStrength = 1.0, HazeBandFrom = 0.0, HazeBandFull = 1.0, HazeBandShown = -1.0;
	/** Where the band was laid for (world), and the sea's square it stands inside (world middle, half its side). */
	FVector HazeBandLaidAt = FVector(1e30, 1e30, 1e30);
	FVector SeaMiddle = FVector::ZeroVector;
	double SeaHalf = 0.0;
	/** The kit for an effect at a world point: the ground's under the clouds' base as drawn there (lifted to 300 m
	 * over the ground under it), the air's above it. Given the kit something is in now, it changes only 50 m past the
	 * base, so a trail along the base does not flicker between them. */
	FBattleEffects* KitAt(const FVector& WorldAt, const FBattleEffects* InNow = nullptr) const;
	/** The kit for what happens on the ground or the sea: the ground's, once the clouds are drawn. */
	FBattleEffects* GroundKit() const;
	void HideTheTable();
	/** Every frame the battle is up: a piece the table stood again (its crowds unfolding under the pointer) is put away. */
	void KeepTheTableHidden();
	void ShowTheTable();
	/** The battle's day light on the table's lamps, said again wherever the room has changed it. */
	void LightTheBattle();
	/** The sky light's lower half laid once for the raid, at the end of Open, for the first eye's light from below, its
	 * capture run and waited for there (inside the press's long frame) instead of on a later frame's draw thread. */
	void SkyLowerOnce();
	/** "-TheaterAirSkyRecapture": the sky light captured again at every step of 0.08 of the light from below (before 24
	 * November); without it SkyLowerOnce lays it once. */
	static bool SkyEveryStep();
	/** SkyLowerOnce has laid this battle's lower half. */
	bool bSkyLowerLaid = false;
	/**
	 * (1.5.1, the opening held.) The Mac's cold Rhineland raids of 24 November (p1, p2 and p4, with the sky light's
	 * capture and without it): every raid, the draw thread took about a second a frame for the two frames after the
	 * press, taking in the scene just made, while the flyover ran and the aircraft jumped; the first raid of a run also
	 * stalled once as the land's picture first went down, and once as the defending fighters' model was first built
	 * mid-flight (the Bf 109's, 258 ms). WarmUp, at the end of Open: the screen black with the raid's title (FAirBattleState
	 * Curtain), the clock held, a small sheet of the land's paint and one of the aircraft's set before the eye, where
	 * they are drawn once under the black. WarmTick, each frame while it holds: every aircraft model of the raid made
	 * (WarmShapes), and the black lifted once WarmQuick frames in a row come quick on both threads, after WarmLeast
	 * seconds, or at WarmMost whatever. "-TheaterAirNoCurtain": the old opening, for the A/B.
	 */
	void WarmUp();
	void WarmTick(float DeltaSeconds);
	void WarmShapes();
	void WarmDone(const TCHAR* Why);
	static bool NoCurtain();
	double WarmBegan = -1.0;
	int32 WarmQuick = 0;
	int32 WarmFrames = 0;
	double WarmSlowest = 0.0;
	bool bWarmShapes = false;
	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> WarmShelf;
	UPROPERTY()
	TArray<TObjectPtr<UObject>> WarmKeep;
	/** The sun a hard small disc while the battle stands (the art director, build 1750); the lamp kept, put back with the table. */
	void TheSun(UDirectionalLightComponent& Key);
	/** Toward the battle's sun, a unit vector in the world: the set piece's own sun where its stage stands; over a raid with
	 * no stage the sun of its place and month at half past noon (AirLand::SunAt; place.lat); with neither, mid-morning
	 * from the south-east. */
	FVector TowardSun() const;
	/** Which way the flat country's sheets face for their light (AirGroundLight, AIR-SCENE.md item 168): up, or by day leaning
	 * toward a low sun, so that a winter noon's ground is not near black. "-TheaterAirOldGroundLight" leaves them flat. */
	FVector LandNormal() const;
	void Feed();
	void Draw(double Real);
	void Play(double Real);
	void PlayEffects();
	void AimEye(double Real);
	void PlaceTags();
	/** (The row "flyCrewStations".) The gong rings on each ship the enemy's aircraft have come near. */
	void CrewsToStations();
	/** A one-shot at a world point, in a distance family of the mix; After: held that many real seconds; Cut: only the first seconds of the take. */
	/** A one-shot at Where in its mix family: After seconds from now, cut off Cut seconds in, begun From seconds into its take.
	 * BigWithin: a big moment when it is heard this near, metres, whatever its name (row "deepsound"; 0: none). */
	UAudioComponent* Sound(const TCHAR* Name, const FVector& Where, const TCHAR* Family, float Volume = 1.0f, float After = 0.0f, float Cut = 0.0f, float From = 0.0f, float Priority = 0.0f, double BigWithin = 0.0);
	/** The take itself begun now; Moment is the name it was asked for by, which the mix's big moments go by. */
	UAudioComponent* SoundNow(const TCHAR* Take, const TCHAR* Moment, const FVector& Where, const TCHAR* Family, float Volume, float Cut, float From, float Priority, double BigWithin);
	// ---- The row "deepsound" (Battle/AirBattleDeep.cpp): with it off none of these is reached, or returns at once. ----
	/** The deep mix's air rows read, once as the battle opens. */
	void DeepOpen(const FString& MixText);
	/** One of a row's takes, after its flash: false where the row gives none and today's take is to play. */
	bool SoundDeep(const DeepSound::Choice* Row, const FVector& Where, const TCHAR* Family);
	/** A bomb of Weight kilograms or a torpedo striking a ship: false where today's sound is to play. */
	bool SoundShipHit(int32 Ship, const std::string& What, double Weight, const FVector& Where);
	/** Each frame, the loops of the ships and the cities that burn; and their end. */
	void DeepFires();
	/** (shipLightGuns, Battle/ShipGunSound.h.) Each frame: the takes of the ships' light guns due now begun, and those of a
	 * battery fallen silent let go. */
	void LightGunsHeard();
	void DeepLoops(const DeepSound::Blaze& Burn, const std::vector<DeepSound::Fire>& Alight, TMap<int32, TObjectPtr<UAudioComponent>>& Loops);
	void DeepEnd();
	// ---- The row "shipalarm" (Battle/ShipAlarm.h; Battle/AirBattleAlarm.cpp): off, both return at once. ----
	/** The ships' alarms read, once as the battle opens. */
	void AlarmOpen(const FString& MixText);
	/** (Row "armsound", Battle/ArmsSound.h; AirBattleDeep.cpp.) The aircraft's guns' deeper takes and the crash of two
	 * aircraft, read and fetched as the battle opens; the row off, nothing. */
	void ArmsOpen(const FString& MixText);
	/** (The same row, air.gunEnds.) A gun has stopped, Burst its take still sounding (null: none is): its last rounds and
	 * what the air gives back, begun where that take was. */
	void GunRings(int32 Gun, const UAudioComponent* Burst);
	/** Each frame: the alarms and shouts due now begun on their ships, and one cut short whose ship is lost. */
	void ShipAlarms();
	/** A moment heard within BigWithin metres dips the rest, as BigMoment's own do. */
	bool DeepMoment(const FVector& Where, double BigWithin);
	USoundBase* SoundOf(const TCHAR* Name, bool bLoop = false);
	/** (release 2, the crew radio) A crew's line by its take's name, from /Game/Campaign/Sounds/Radio (Tools/build_sounds.py
	 * brings Sounds/Radio in); null when it is not there. */
	USoundBase* RadioOf(const FString& Take);
	/** (release 2, the crew radio, with flyCrewRadio on only) Each frame after the show advances and before its effects
	 * are played and cleared: the director stepped, each line it begins laid on at the eye, the line's level kept to the
	 * eye's distance from its crew. */
	void RadioTick(double Real);
	/** (release 2, the crew radio's listening run, with its switches only) Each frame after RadioTick: the eye kept with
	 * the first box's run lead, the recording begun and ended at its air times, then the quit. */
	void ListenTick();
	USoundAttenuation* FamilyOf(const TCHAR* Name);
	void EngineSounds();
	void TakeShots(double Real);
	/** The picture run's log line for a strategy picture: how it was framed and where the aircraft stood from the look. */
	void StrategyShotLog(const FString& Name) const;
	/** An order to the rules; bQuiet: with no stamp heard, and nothing said where it cannot be given. */
	bool Order(const FString& Command, bool bQuiet = false);
	FVector World(double X, double Y, double Z) const;
	FVector WorldVector(double X, double Y, double Z) const;
	bool BoardUnder(const FVector2D& Pixel, double Height, FVector2D& OutBoard) const;
	int32 TagUnder(const FVector2D& Pixel) const;
	/** The close view on, riding aircraft Key of squadron Group, chosen by him (kept until he steps or it is gone). */
	void RideOn(int32 Group, int32 Key);
	// ---- The camera (11 December 2026, Brian's items 13, 14, 15 and 25 after his play of a 3D air battle; the camera
	// helper, Battle/AirBattleCamera.cpp). Each behind its own row of the Battle rules card, read once as a battle opens;
	// with a row off, its part is never called, or returns at once, and the scene is as it was. ----
	/** The camera's rows read into the battle's state ("flyPaceEase", "flyNoStall", "flyFollowKeep", "flyClimbShot",
	 * "flyLockOn"; FLandLive::RuleNow), the flight core's SetNoStall with them; one log line when any is on. */
	void CameraRowsRead();
	/** A single click, with the lock's row or the follow's on: true when the camera took it (an aircraft flown with or
	 * let go, a squadron followed, the sky clicked), so PickAt does nothing more; false, the old pick. */
	bool PickCamera(const FVector2D& Pixel, bool bAdd);
	/** A double click, with the lock's row or the follow's on: true when the camera took it (the aircraft under it ridden,
	 * or with the follow's row the squadron whose tag is drawn there, never the nearest formation's within 60 px). */
	bool RideCamera(const FVector2D& Pixel);
	/** A tag as drawn under the pixel (TagUnder's first half: never the nearest formation's): -1 none. */
	int32 TagBoxUnder(const FVector2D& Pixel) const;
	/** The aircraft drawn under the pixel, flying and shown (AirDesk::PlaneAt on each one's spot): its key, -1 none. */
	int32 PlaneUnder(const FVector2D& Pixel) const;
	/** (AIR-SCENE.md item 158) The ship under the pixel, by her lock's key (AirShipStay::KeyOf), -1 none. */
	int32 ShipUnder(const FVector2D& Pixel) const;
	/** The row "flyLockOn": the eye on a boom about aircraft Key (FreeEye), its label made; a second aircraft is a skip.
	 * A ship's key: the eye goes to her and round her (AimShip). */
	void LockOn(int32 Key);
	/** AimLock's for a ship: her frame, and the first look at her (heading, height and distance: AirShipStay::ViewOf). */
	bool AimShip(double Real);
	void WantShip(const AirShow::Ship& Her);
	/** Let go of the aircraft flown with: the eye glides back into the strategy view (LockGlide), on its squadron with
	 * the follow's row on. Why, for the log. */
	void LockLetGo(const TCHAR* Why);
	/** The lock dropped at once, no glide (a ride, a cut as every ride is). */
	void LockDrop();
	/** The locked view's frame (AimEye, before the close view): false when nothing is locked, or it has just let go. */
	bool AimLock(double Real);
	/** The glide from the lock's last eye into the strategy view's (From looking at Look), at the end of AimEye. */
	void LockGlide(double Real, const FVector& From, const FVector& Look);
	/** The lock's label's place on the screen, under its aircraft (PlaceTags). */
	void CameraTags();
	/** The row "flyFollowKeep" in the strategy view: the squadron followed (Watch) still up, else the nearest (FollowOn). */
	void FollowWatch();
	/** Squadron Gone has none left in the air: the nearest aircraft to the eye of another squadron of its side and kind,
	 * said on the screen (AirDesk::GoneWords). Returns its squadron (-1 none), its aircraft in OutPlane. */
	int32 FollowOn(int32 Gone, int32& OutPlane);
	/** The camera's buttons: "unlock" (Esc, flying with an aircraft), "unwatch" (Esc, following a squadron). */
	void CameraPress(const FString& Button);
	FString ModelFor(const FString& Model, const FString& Nation, bool bFighter) const;
	/** The name of the file such a model is drawn from, whether or not there is one. */
	FString FileFor(const FString& Model) const;
	/** Whether the row "flyMustangMetal"'s Mustang stands this month: her bare metal file read, and its scheme begun. */
	bool BareStands() const;
	/** Every model file WarmShapes will ask for, read at once on other threads from the moment the battle opens
	 * (FMiniatureMesh::ReadTogether; AIR-SCENE.md item 166). Off: -TheaterAirReadLate, each as it is first asked for. */
	void ReadModels();
	/** The Battle rules card's "Finer B-17" (rule "b17Fine"), read once as a battle begins into its state's B17FineOn and
	 * the flight core's AirShow::SetFineB17; off when the file is not in the build. */
	void B17FineRead();
	/** The Battle rules card's "B-17 paint sheen" (rule "flyB17Sheen", with the Finer B-17) and "Silver Mustang" (rule
	 * "flyMustangMetal"), read once as a battle begins, after B17FineRead and before any shape is made, into SheenNow,
	 * BareNow and its state's B17SheenOn and MustangMetalOn (Battle/AirSheen.h). */
	void B17SheenRead();
	void MustangMetalRead();
	/** The most close-up shapes of the finer B-17 a battle makes (-TheaterAirB17FineNear=N, 8 unless asked), and whether
	 * this aircraft may go to its close-up shape now: any aircraft but a finer B-17, one whose close-up shape is made,
	 * or one while fewer than the most are made. */
	static int32 B17FineNearMost();
	/** The Battle rules card's "New B-17" (rule "flyB17New", with the Finer B-17), read with it (B17FineRead) into its
	 * state's B17NewOn and the flight core's AirShow::SetNewB17; off, said once, when a file or a material of hers is not in
	 * the build. The rest is AirBattleHull.inl's: how many of her a battle makes close to (they share her meshes); her
	 * meshes made; a shape's paint begun; the paint that is laid made a mesh, one a frame; an aircraft's parts hung on her
	 * mesh; a part turned about Pivot; what Draw does with her each frame she is near; her parts shown, sorted, taken down;
	 * and the strikes in Loose laid on the skin that is seen. */
	void B17NewRead();
	static int32 HullNearMost();
	/** An ink on one of her materials, null where it is missing or older than this build; her glass's; an ink's finish by a look,
	 * her skin's or what is laid over it; and that ink again as one of AirHullOwn::DirtOf wears it. */
	UMaterialInstanceDynamic* HullInkOf(const TCHAR* Name, const TCHAR* Sentinel, float Edition);
	UMaterialInstanceDynamic* HullPaneOf();
	void HullFinish(UMaterialInstanceDynamic& Ink, bool bSkin, const AirHull::FLook& Look) const;
	UMaterialInstanceDynamic* HullShade(UMaterialInstanceDynamic& Ink, bool bSkin, const AirHull::FLook& Look, const AirHullOwn::Dirt& Each);
	bool HullReady();
	/** Her six sheets in her inks and her pack read: at once where they were as the battle opened, else now, when the first of
	 * her is made (tc.Speed.HullAsked). False, said once by HullReady's one try, where one cannot be read. */
	bool HullSheets();
	void HullPaint(const FString& Shape);
	/** Whether her group's letter stands on a triangle, by the group's name (AirHullOwn::OnTriangle). */
	bool HullTriangle(const AirShow::PlaneOut& P) const;
	void HullTick();
	/** Begins laying what the first of HullOwnWants wears of her own, a couple at a time (AirParts::HullOwnAtOnce). */
	void HullOwnBegin();
	/** Asks for what a bomber still far off wears of her own, once the opening's work is done: a cut to her finds it laid. */
	void HullAhead(const FPlaneMade& Made, const AirShow::PlaneOut& P, double Away);
	bool HullHang(int32 Key, UProceduralMeshComponent* Mesh, FPlaneMade& Made);
	/** One of her meshes hung on To in her own tone of paint, her file's origin at its place there. */
	UStaticMeshComponent* HullHung(USceneComponent* To, UStaticMesh* Each, int32 Key, const FVector& Middle, bool bShadow);
	void HullTurn(FPlaneMade& Made, const FString& Part, const FVector& Middle, const FVector& Pivot, const FQuat& Turn);
	void HullFly(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const AirShow::PlaneOut& P, double Away);
	/** Paint laid and made a mesh, hung over her (null while it is not made). */
	UStaticMeshComponent* HullOver(UStaticMesh* Laid, USceneComponent* To, int32 Key, const FVector& Middle);
	/** A mesh of hers in the inks of the bomber of that key: as dirty as she is. */
	void HullDirty(UStaticMeshComponent* Part, int32 Key) const;
	/** (the row "flyTornOff") The same paint on these of her parts alone: put together on a thread from the first time it is
	 * asked for, null while it is not made or where they wear none; and whether it is made, or there is none to make. */
	UStaticMesh* HullCut(const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>& Laying, int32 Mask);
	bool HullCutReady(const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>& Laying, int32 Mask);
	/** Whether she may be drawn without these parts now: once the paint left on her and that on what leaves her is cut, for her
	 * and for any that tore in the same frame; those begun and asked after; and each frame's look at them all, before
	 * anything is drawn. */
	bool HullMayTear(const FPlaneMade& Made, int32 Key, int32 Gone);
	bool HullTearCut(int32 Key, const FHullTear& Tear);
	void HullTearsTick();
	/** The row "flyTornOff" (AirBattleHull.inl): her torn meshes made with the rest; whether an aircraft is to be drawn close
	 * to whatever its distance, as something of it has gone; those parts taken off her (HullFly); the soot behind her dead
	 * engines; a wreck's piece drawn as her own wing, tail or fuselage (false: not one of hers, drawn as any other); one
	 * such taken down, and those no longer told of. */
	/** Whether a B-17 is among the aircraft this battle is known to fly, and she is the new one; has her cut and filled on a
	 * thread of its own (AirHull::TearAside), as the battle opens; and the meshes made of it, waiting for it where need be. */
	bool HullFlies() const;
	void HullTearBegin();
	void HullTearReady();
	bool HullTorn(const FPlaneMade& Made, const AirShow::PlaneOut& P) const;
	void HullTear(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const FVector& Middle, int32 Key, int32 Gone);
	void HullHangTorn(USceneComponent* To, int32 Key, const FVector& Middle, bool bShadow, int32 Mask, TArray<TWeakObjectPtr<UStaticMeshComponent>>& Into);
	UStaticMesh* HullSootOf(int32 Engine, int32 Sooted);
	bool HullPiece(const AirShow::Thing& T, const FVector& At);
	void HullPieceDrop(FHullPiece& Piece);
	void HullPiecesTick();
	/** The row "flyRealWreck" (AirBattleWreck.inl): read as a battle opens; a piece the flight core throws drawn as the wing,
	 * tail, body or torn skin of the aircraft it came off (Away: metres through the battle's lens; false: the plain box); what
	 * is left of one that has lost a wing or her tail drawn in place of her whole shape (WreckHolds: whether it is to be;
	 * false from WreckRest while it is being cut); and those no longer told of taken down. */
	void WreckRead();
	bool WreckPiece(const AirShow::Thing& T, const FVector& At, double Away);
	bool WreckHolds(const FPlaneMade& Made, const AirShow::PlaneOut& P, double Away) const;
	bool WreckRest(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const AirShow::PlaneOut& P, double Away);
	void WreckTick();
	FWreckCut* WreckCutOf(const FWreckPiece& Piece);
	void WreckPaint(FWreckPiece& Piece, const FPlaneMade& Made, int32 Key, double Away) const;
	UProceduralMeshComponent* WreckMeshOf(FWreckPiece& Piece, USceneComponent* On, bool bShadow);
	FString WreckShapeOf(const FPlaneMade& Made, double Away) const;
	void HullShow(FPlaneMade& Made, bool bShow);
	void HullSort(FPlaneMade& Made, int32 Order);
	void HullDrop(FPlaneMade& Made);
	bool HullStrikes(FPlaneMade& Made, const TArray<int32>& Loose);
	/** Her bay doors turned to stand as open as Bay (0 shut, 1 open); and whose pack and parts an aircraft drawn by meshes of
	 * her own wears, the new B-17's or her type's. */
	void HullBay(FPlaneMade& Made, double Bay);
	TSharedPtr<const AirHull::FPack, ESPMode::ThreadSafe> HullPackOf(const FPlaneMade& Made) const;
	const TArray<FString>& HullNamesOf(const FPlaneMade& Made) const;
	/** Any other painted aircraft (AirBattleSkins.inl), each as the new B-17's of the same name: whether the battle has them on;
	 * a type, and a nation's sheets of it, asked for the first time a shape of it is made (null: not painted); its meshes made,
	 * one type's or every type's; whether a shape is a painted one's; its marks laid on its skin; those made a mesh, one a
	 * frame; one hung on her mesh; what Draw does with her each frame she is near; and a mesh of hers as dirty as she is. */
	void PlaneSkinsRead();
	TSharedPtr<FSkinKind> SkinKindFor(const FString& Kind);
	TSharedPtr<FSkinSet> SkinFor(const FString& Name);
	bool SkinReady(FSkinKind& Of);
	void SkinsReady();
	bool SkinWorn(const FString& Shape) const;
	void SkinPaint(const FString& Shape);
	void SkinTick();
	bool SkinHang(int32 Key, UProceduralMeshComponent* Mesh, FPlaneMade& Made);
	void SkinFly(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const AirShow::PlaneOut& P, double Away);
	/** (item 138) Her own number begun on the painters' threads, as Want asks; asked for ahead of need, as HullAhead does; and the
	 * inks and the body its mesh is made with (false: hers are not made yet). */
	void SkinNumber(int32 Key, const FHullWant& Want);
	void SkinAhead(const FPlaneMade& Made, const AirShow::PlaneOut& P, double Away);
	/** Her own number as laid (null: not yet, or one laid for another type she flew as before the scene named hers). */
	TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe> SkinOwnOf(const FPlaneMade& Made, int32 Key) const;
	bool SkinOwnInks(int32 Key, TArray<UMaterialInterface*>& Inks, const UStaticMesh*& Body);
	void SkinDirty(UStaticMeshComponent* Part, const FSkinSet& Set, int32 Key) const;
	/** The share of the raid's dirt she wears (AirHullKinds::DirtOf), by her key. */
	int32 SkinShare(int32 Key) const;
	/** The row "flyFarPaint" (AirBattleFar.inl): read as a battle opens; a painted shape's inks past 300 m; its paint begun on a
	 * thread of the painters' (null: she is drawn there as before), and made a mesh a frame; an aircraft drawn so for this frame,
	 * as a copy (false: not ready, or not one of them); her own mesh whole again, after showing a stopped airscrew's blades alone;
	 * and whether she stays close to for the strikes on her, which are laid on her near skin. */
	void FarPaintRead();
	TSharedPtr<FFarSet> FarSetFor(const FString& Shape);
	TSharedPtr<FFarPaint> FarPaint(const FString& Shape);
	void FarTick();
	bool FarDraw(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const AirShow::PlaneOut& P, const FTransform& Now, double Seen, bool bStopped);
	void FarBladesOff(FPlaneMade& Made, UProceduralMeshComponent* Mesh);
	bool FarStruck(const FPlaneMade& Made, int32 Key) const;
	/** The panes she is drawn with now, clear or painted, three corners a pane in her mesh's own frame (none on a far shape). */
	TArray<FVector> PanesOf(const FPlaneMade& Made, UProceduralMeshComponent* Mesh) const;
	/** Her own meshes' skin (Made.bHull) within Reach metres of a place on it, three corners a triangle, in the same frame. */
	void HullAround(const FPlaneMade& Made, const FVector& At, double Reach, TArray<FVector>& Into) const;
	bool B17FineNearRoom(const FPlaneMade& Made, int32 Key);
	/** Whether she draws meshes every one of her type draws (the new B-17's, a painted type's of the finer eight), so that
	 * being near costs her draws alone; and the keys of those of them drawn close to this frame, in order, the nearest of
	 * each lot (AirNearest::Take, before the frame's aircraft are drawn). */
	bool NearShared(const FPlaneMade& Made) const;
	/** How far off she is for that: as far as she looks through the eye's lens where her meshes are shared, else as she is
	 * (AirNearest::Seen); and how much this frame's lens enlarges, 1 with -TheaterAirNoNearLens. */
	double NearAway(const FPlaneMade& Made, double Away) const;
	double NearLens = 1.0;
	void NearRoomFor(const std::vector<AirShow::PlaneOut>& Drawn, const FVector& EyeAt);
	std::vector<int> NearKeys;
	bool bNearRoomSaid = false;
	/** Whether the log has said the most finer B-17 close-up shapes are made, this battle. */
	bool bB17FineHeldSaid = false;
	/** The Battle rules card's "Finer bombers and attack aircraft" (rule "flyPlanesFine", AIR-SCENE.md item 100), read once
	 * as a battle begins into its state's PlanesFineOn and the flight core's AirShow::SetFinePlanes; off when any of the
	 * eight files is not in the build. */
	void PlanesFineRead();
	/** The most close-up shapes of the finer eight a battle makes, together (-TheaterAirPlanesFineNear=N, 8 unless asked),
	 * and whether this aircraft may go to its close-up shape now (asked through B17FineNearRoom). */
	static int32 PlanesFineNearMost();
	bool PlanesFineNearRoom(const FPlaneMade& Made);
	/** Whether the log has said the most of the finer eight's close-up shapes are made, this battle. */
	bool bPlanesFineHeldSaid = false;
	/** The Battle rules card's "Raids fly at the slower, real pace" (rule "airRealPace", AIR-SCENE.md item 84), read once as
	 * a battle begins into its clock (AirDesk::Clock::SetRealPace): on, x1 runs what x1/2 ran. Never for a picture run
	 * (-TheaterAirBattleShots), the timing eye (-TheaterAirTimeEye) or a run of fixed steps (-benchmark, -UseFixedTimeStep,
	 * -Deterministic: FApp::IsBenchmarking or FApp::UseFixedTimeStep; -fps=N alone only sets the step's length): their
	 * timings are today's and keep x1 at real time. */
	void RealPaceRead();
	/** (Release 2, the Battle rules card's "The camera watches the bomb run", row flyBombEye) The bomb run watched on the
	 * strategy camera (AirDesk::BombEye, in the state): the eye set where it says, true; false where it says nothing or
	 * the camera is his (given up for the battle). Called in AimEye before the strategy camera. */
	bool BombEyeAim(double Real);
	/** The lens opened Stops more than the battle's own, as the bombs ridden down go under a deck; 0: as it was. */
	void Iris(double Stops);
	/** (Release 2, the row "flyCityBurns", AirBattleCity.cpp) The fires a raid's bombs light: the row read as the battle
	 * opens; each bomb that lands; each frame, the fires whose moment has come; and the last look back at them, watched
	 * each frame (bRunning: the clock ran in it) and laid by BombEyeAim. */
	void CityRead();
	void CityStruck(double Now, double X, double Y, double Kilograms, const FString& OnWhat);
	void CityFires(double Now);
	void CityLook(double Real, bool bRunning);
	/** (Release 2, the row "flySharpTown", AirBattleTown.cpp) Each frame until it is laid: the target's quarter asked for
	 * once the country lies and the take-off's field is done with, painted on the painters' threads, and laid. */
	void TownStep();
	/** Whether it lies there, its points kept. */
	bool TownLies() const;
	/** The ink it is worn in: the ground's, and its fourth byte a light of its own; the plain ground's without M_AirTown. */
	UMaterialInstanceDynamic* TownInkOf(UTexture2D* Picture);
	/** The points of it that changed, sent with their smaller copies. */
	void TownSend(const int Box[4]);
	/** (AIR-SCENE.md item 216, AirBattleHarbour.cpp) Whether the raid is on a harbour on the board's own coast: the stage's
	 * water, and round it the board's painted country, cut along the shore. */
	bool OnHarbour() const;
	/** That country's plain land, and the shore round the bay, dry at the top and wet at the foot (LayGround). */
	void LayHarbour(const FColor& Plain, const FColor& Dry, const FColor& Wet);
	/** A picture's sheet of it, High metres up: the land inside Whole and outside Hole, in squares of about Cell metres. */
	void CutToCoast(const AirShore::Box& Whole, const AirShore::Box* Hole, double Cell, double High, TArray<FVector>& Points, TArray<int32>& Triangles, TArray<FVector2D>& Uv) const;
	/** ScarLand's crater on it. */
	void TownScar(double X, double Y, double Kilograms);
	/** (Release 2, the row "flyGrandTrails", AirBattleVapour.cpp) The high bombers' trails: the row read as the battle opens,
	 * once its sky is laid; after EVERY S.Show.Advance, where each trailing aircraft is (a flight under a black frame
	 * leaves its trail too); once the frame's eye is set, the ribbons begun on a worker; and at its end, sent. */
	void TrailsRead();
	void TrailsFly();
	void TrailsBuild();
	void TrailsShow();
	/** (Release 2, a raid by night he flies himself, the row flyNight, AirBattleNight.cpp) Whether it is one, read as the
	 * battle opens, with the night's light; its sky and lamps, once the table's are put away, and its lens; each frame after
	 * the show's own step, what its lights do; at the eye's place, the stars, the lamps and the lights' shapes, begun on a
	 * worker; at the frame's end, sent; and a bomb on the ground. NightEnd takes it all away. Off, or by day, nothing. */
	void NightRead(const std::vector<AirShow::Group>& First);
	void NightSky(UDirectionalLightComponent& Key);
	void NightLens(struct FPostProcessSettings& Lens) const;
	void NightStep();
	void NightBuild();
	void NightShow();
	void NightBomb(double Now, double X, double Y, bool bFirst);
	void NightEnd();
	bool NightMesh();
	/** What the hour does to smoke, and the clouds' light. */
	FLinearColor NightSmoke() const;
	FLinearColor CloudLight() const;
	/** Whether the painted ground is there to burn: its near picture laid, its pixels kept, and no 3D ground over it. */
	bool CityPicture() const;
	/** (Release 2, the row "flyShipFilm", AirBattleShipFilm.cpp) The attacks on ships, filmed: the row read as the battle
	 * opens; watched each frame (bRunning: the clock ran in it) and laid by BombEyeAim; what the clock says while it is on;
	 * the torpedoes' tracks on the sea; and the side of a ship a torpedo struck her on (+1 or -1 as AAirStage::Hit's Side;
	 * 0: not known, or another strike, or the row off). */
	void ShipFilmRead();
	void ShipLook(double Real, bool bRunning);
	const char* ShipFilmTag() const;
	void ShipTracks();
	double ShipStruckSide(int32 Ship, const FString& Strike) const;
	/** (Release 2, the row "flyBailFilm", AirBattleBailFilm.cpp) A crew that bails out, filmed: the row read as the battle
	 * opens; watched each frame (bRunning: the clock ran in it) and laid by BombEyeAim. */
	void BailFilmRead();
	void BailLook(double Real, bool bRunning);
	/** (Release 2, the row "flyClashFilm", AirBattleClashFilm.cpp) The first attack, filmed: the same two. */
	void ClashFilmRead();
	void ClashLook(double Real, bool bRunning);
	/** (Release 2, the row "flyCrashFilm", AirBattleCrashFilm.cpp) A collision, filmed: the same two; and what the clock says
	 * while it is on. */
	void CrashFilmRead();
	void CrashLook(double Real, bool bRunning);
	const char* CrashFilmTag() const;
	/** (Release 2, the row "flyRoam", AirBattleRoam.cpp) The camera goes about the battle while his hands are off: the row
	 * read as the battle opens; watched each frame after the others (bRunning: the clock ran in it) and laid by BombEyeAim. */
	void RoamRead();
	void RoamLook(double Real, bool bRunning);
	/** (The same) Before the films are watched: how long the picture has stood, and whether another shot is to have it at once. */
	void PictureStands(double Real);
	/** (Release 2, the row "flyLastShot", AirBattleLast.cpp) The battle over, those who are left fly on home and the camera has one
	 * last shot of them: the row read as the battle opens; the battle time to draw this frame at (the one it was given until the
	 * battle is over); and the shot watched, each frame after the others, laid by BombEyeAim. */
	void LastRead();
	double LastFlown(double Real, double Till);
	void LastLook(double Real);
	/** (Of the same row) The smoke behind one that burned through a hurried stretch, laid as she flew it, before this move of its
	 * trail (Key; in Kit; burning so since Lit). */
	void SmokeWhole(FBattleEffects& Kit, int32 Key, double Now, double Lit, const FVector& At, const FVector& Velocity);
	/** (Release 2, the row "flyTipVapor", AirBattleTips.cpp) Vapor off the wingtips of an aircraft that pulls hard: the row read as the
	 * battle opens, after the trails' (TrailsRead: it is laid in their mesh); each frame, how each aircraft flies as drawn; and where
	 * the wings of a shape end, in its own frame (false for a shape not made). */
	void TipsRead();
	void TipsFly();
	bool WingTipsOf(const FString& Shape, FVector& Port, FVector& Starboard) const;
	/** (Release 2, the row "flyHoldFight", AirBattleHold.cpp) What the strategy camera holds when nothing is chosen, or of
	 * the squadron followed: the row read as the battle opens; each frame of the strategy camera, where to look (the show's
	 * metres), the span of what is held, and how far off to stand at the player's own zoom. False: AimEye's own pick, as it
	 * was. bLookSet comes back false where it has gone over to something far off: a cut. */
	void HoldRead();
	bool HoldAim(double Real, FVector& OutFocus, double& OutSpan, double& OutAway);
	/** (Release 2, the row "flyFightView", AirBattleView.cpp) Which way the strategy camera looks at a fighter it holds: the
	 * row read as the battle opens; each frame of the strategy camera, the turn and the tilt laid over his own; and his
	 * hand on the camera, which takes them into his own and ends it until the picture is next cut. */
	void FightViewRead();
	void FightViewLook(double Real, const AirShow::Vec& Focus, double Away, double& Heading, double& Down);
	void FightViewTaken();
	/** The look (the show's metres), moved so far that the fighter held stays in the picture; the row off, as it is. */
	AirShow::Vec FightViewKeep(double Real, const AirShow::Vec& Look, double Away, double Heading, double Down);
	/** (Release 2, the row "flyRoughAir", AirBattleRough.cpp) The rough air: the row read as the battle opens; a frame's step,
	 * after the show's and before its effects are played; where an aircraft is drawn and how she stands; and where an effect
	 * that belongs to one is played. Off, each as the show has it. */
	void RoughRead();
	void RoughStep();
	AirRough::Pose RoughLaid(const AirShow::PlaneOut& P) const;
	AirShow::Vec RoughAt(const AirShow::Fx& E) const;
	/** (its eye on last frame; the strategy camera's distance, turn and tilt as it took the eye, a drag or the wheel since
	 * giving it up (and the hand it took the eye with: FAirBattleState::BombEyeHand); its facing, eased) */
	bool bBombEyeOn = false;
	FVector BombEyeAsked = FVector::ZeroVector;
	FRotator BombEyeFacing = FRotator::ZeroRotator;
	/**
	 * The timing eye (development only: "-TheaterAirTimeEye=box", "=far" or "=both" on the command line; no row,
	 * no option, nothing changes without the word). For the Mac's timing run, which wants no hands: from two seconds
	 * after the battle begins until it ends, whatever else would move the camera, the eye is held on the largest bomber
	 * group still up: "box" rides a bomber in its middle from behind and above as the close view rides a bomber (her
	 * neighbours' close-up shapes filling the picture), "far" stands a kilometre from the group's middle, level with it
	 * and abeam, looking at it; "both" is box for two minutes, then far. The box's rider counts as ridden for the
	 * close-up copies' bound (B17FineNearRoom), as the close view's does. Every five seconds one line, "Air battle: time eye ...", with the speed log's frames a
	 * second and worst frame (TheaterSpeed::LastWindow; the eye turns the speed log on) and the counts of the shapes
	 * drawn; once the battle is over the run quits, as the picture run does. Set after AimEye, each frame.
	 */
	void TimeEyeAim(double Real);
	/** (the timing eye's: the bomber ridden and her group, when it began, its way ahead eased, its next line, its quit) */
	int32 TimeEyeKey = -1;
	int32 TimeEyeGroup = -1;
	double TimeEyeFrom = -1.0;
	FVector TimeEyeAhead = FVector::ZeroVector;
	double TimeEyeLogAt = -1.0;
	bool bTimeEyeQuit = false;
	/** The key of an aircraft's shape in AirParts::Shapes (its near shape, and its far one under "|far"), the shapes
	 * made the first time they are asked for (once a run: they are kept from raid to raid). */
	FString ShapeFor(const FString& Model, const FString& Nation, bool bFighter, double Span, bool bTorpedo, bool bTriangle, int32 Own = 0);
	/** Aircraft Key's mesh, made the first time; bTorpedo for one of a torpedo group (a model with both loads carries its torpedo). */
	UProceduralMeshComponent* PlaneMesh(int32 Key, const FString& Model, const FString& Nation, bool bFighter, double Span, bool bTorpedo, bool bTriangle);
	/** Shows aircraft Key's near shape (made the first time) or its far one. */
	void PlaneNear(int32 Key, UProceduralMeshComponent* Mesh, bool bNear);
	void ShowScreen();
	void HideScreen();
	void Finish();
	/**
	 * (Release 1.5: never a raid with no way out) His live raid's rules kept failing: the scene closes as CONTINUE closes
	 * it (Finish), with no result, so the campaign books nothing and its raid card comes back with FLY THE RAID on it.
	 * Before this the battle never reached its end, no after card and no CONTINUE came, and the campaign took no order,
	 * key or month's end behind it: the game had to be quit.
	 */
	void WayOut(const TCHAR* Why);
};
