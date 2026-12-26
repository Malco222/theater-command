#pragma once

#include "CoreMinimal.h"

class ACampaignPlayerController;
class AAirBattle;
class ALandBattle;
class SLandBattleScreen;
struct FKey;

/**
 * A development tool, not part of the game. Started with "-TheaterSteps=<file>" beside "-TheaterShots=<folder>", it
 * plays the playtester's step file in the picture window: every step is done as the player's own hand would do it
 * (a click on a province, a right-click with what is in hand, a press on a button found by its words), and for
 * every step it writes one line of steps.jsonl and a picture. The same file is played on the browser game, which
 * writes the same log: laid side by side, a step that works there and fails here is a fault of this table.
 *
 * (Brian, 17 November 2026: "i want the playtester to really click everything to make sure it works in the 3d game
 * too". The rule every step is held to: a click does something, or the game says why not.)
 *
 * An air battle he flies himself covers the map, and the map's keys do not reach it. Two verbs play it as his hand on
 * the battle screen does (release 1.5's Mac runs, Part B):
 * - "air-key WHAT": a key of the air battle screen. continue (Return on the after card; KEEP FIGHTING on a question),
 *   chase (C: the chase view on or off), next / prev / up / down (the arrows in the chase view: along the squadron, or
 *   to the last or next squadron), pause / play / space (Space), x0.5 / x1 / x2 / x4 (1 to 4), skip, escape. As on the
 *   keyboard, any key pressed during the opening flyover only skips it. With the plainer screen's row on (flyClearHud)
 *   its own keys too, through Slate: 1 to 9 and tab (a squadron in hand), h r l g t f (orders), j (LOCK ON), m (the
 *   map), b (the staff), slower / faster (the minus and plus keys), and attack (as a right click on the map on the
 *   first of the enemy's squadrons). The step's note carries what the screen said.
 * - "air-wait WHEN": the picture waits on the battle. A number is the battle's clock (212: battle second 212); a number
 *   and s is real seconds from the line (20s); flyover waits for the opening flyover to end; card for the after card. A
 *   wait for seconds ends early if the after card comes. At most 15 minutes (30 where the battle's clock runs the
 *   raids' slower pace, row airRealPace, AIR-SCENE.md item 84: its x1 takes twice as long to watch). Its frames are
 *   timed as any step's, so a wait reads the battle's frame rate over that span.
 * Neither waits for the table to be still first (the raid keeps it busy until it is handed back), and the press that
 * opens the raid (FLY IT YOURSELF) takes its picture a second in, in the flyover. The picture is the battle screen.
 *
 * (Release 2, the scramble offer.) Where the month stops on a SCRAMBLE card (the Battle rules card's "Scramble your
 * fighters" on, -TheaterAirRuleDefend; -TheaterAirScrambleDemo for the bridge's stand-in), END THE MONTH's step ends with
 * the card up, and the file answers it with "press SCRAMBLE" or "press LEAVE IT TO THE STAFF" (its tick: "press Settle
 * the rest of this month's raids"). SCRAMBLE opens the battle as FLY IT YOURSELF does: an air step. Its "air-key
 * continue" hands the month back, and that step waits for the month's end and answers its screens as END THE MONTH's does;
 * so does the step that presses LEAVE IT TO THE STAFF.
 *
 * A land battle he fights himself (FIGHT IT YOURSELF) covers the map too. Three verbs play it with his own keys and
 * clicks, sent through Slate (FSlateApplication's key and mouse events), so the battle screen's own handlers take them
 * (release 1.5's ALL FALL BACK checks, the release lead 23 November 19:11Z):
 * - "land-key KEY": L, Esc, H, G, R, F, X, K, T, B, Tab, C, V, W / A / S / D, Q / E, the arrows, Space, Enter, 1 to 3.
 *   The view's keys (W A S D, Q E, the arrows) are held a second, as a hand holds them, and let up before the picture.
 *   1 to 3 are the pace, x1, x2 and x4, also where the number keys hold the groups (release 2, the rule `groups`); there
 *   "group 1" to "group 9" press a group's key, and "slower" and "faster" the minus and plus keys. I, J, M, U, O and P
 *   are pressed by their letters.
 * - "land-click WHAT": a button by its words (ALL FALL BACK: the question's own where it is up, else the bar's; KEEP
 *   FIGHTING; FILM; PURSUE; END THE BATTLE; CONTINUE; or action:<what it does> for any other), "field" (the left button mid-screen),
 *   "field-right" (the right button there), "drag" (a box dragged across the middle with the left button) or "enemy" (no
 *   press: the pointer rests on the name of the enemy unit nearest the middle, through any land-wait after it, for its card
 *   and, with a unit in hand and the rule `odds`, what an attack would cost, which the expect word "odds" asks for).
 * - "land-wait WHEN": battle seconds (150), real seconds from the line (20s), "begun" (the night and the placing over),
 *   "contact" (the armies met), "broken" (an army has broken; where he won, the question PURSUE or END is up, release 2's
 *   rule `pursue`), "opening" (his chief of staff's sign is up, release 2's rule `opening`; or an army has broken, and none
 *   is to come) or "card" (the after card). At most 15 minutes. A run by a step file ends the battle at the break by
 *   itself, ten seconds after the question comes up, unless a step answers it first or -TheaterLandAfterBreak=pursue is
 *   given.
 * Each logs what the screen holds as its picture is taken: the battle second and pace (or paused), whether ALL FALL
 * BACK's question is up, whether the army is falling back, and what the step changed: an order sent, the hand, the
 * view moved, the pace. Expect words for them: does, nothing (no order, hand, question, film or pace changed), asks (the
 * question up), closed (no question and not falling back), falls-back, view, paused, running, order (an order went),
 * odds (the enemy unit pointed at says what an attack would cost), card (the after card).
 *
 * (Release 2, tc.Map.Trackpad; Brian, 16 December 2026: "not easy to move around the map".) Three verbs play the map
 * under the hand, each through the controller's own door for it (the trackpad's TakeTrackpad, the wheel's WheelAt, the
 * left button's double click), at "the pointer": where the place last named by point-at stood on the screen as it was
 * pointed at (the window's middle before any), so that a zoom held under the pointer keeps that place there.
 * - "wheel WHAT": notches of a mouse's wheel at the pointer, "in 3" (toward the table) or "out 2".
 * - "gesture WHAT": a trackpad's two fingers at the pointer, in twelve small events as the Mac sends them: "slide DX DY"
 *   (points, the way the fingers go: "slide 480 0" is a third of Brian's window to the right), "alt-slide DX DY" (with
 *   Option held: tilt and turn), "pinch AMOUNT" (the spread's change, + apart: 0.3 is three notches in) or "twist
 *   DEGREES".
 * - "double-click PLACE": both clicks of a double click on the place's middle as it stands on the screen.
 * Each logs the eye before and after (where it looks, its zoom, heading and tilt) and how far the place pointed at
 * (wheel) or double-clicked (the screen's middle) lies from where it should. Expect words: "view" (the eye moved) and
 * "stays" (it moved, and the place pointed at is still under the pointer, within 6 points).
 *
 * (Release 2, row shipanswers; Brian, 25 December 2026: "Like planes I want ships to have real sounds when I click on
 * them".) "click-fleet NAME": a left click on that fleet's figure. "select-unit" picks up one of his own fleets and no
 * other; this looks at another country's, or at one known only from a report ("German ships reported": the first of that
 * name), and attacks an enemy's with the fleet in hand. MISSING where no such fleet has a figure, or a card lies over
 * the table.
 * (Row armyanswers.) "click-army NAME": a left click on the flag of his own army, by a corps in it or by the place it
 * stands in: it is in hand, and heard, which "select-unit" leaves out. "click-airfield PLACE": a left click on that place's
 * airfield with nothing in hand: its page opens. MISSING where there is none, or a card lies over the table.
 * "press-option TITLE": the button on a row of the OPTIONS page, which must be open, found by words of the row's title:
 * the button itself reads only ON or OFF, as its neighbours do. The note says what it read and what it reads now.
 */
class FStepPlayer
{
public:
	/** Reads the step file. False where there is none, or nothing in it. */
	bool Load(const FString& File, const FString& InFolder);
	/** One frame of the run. False when the last step has been played and logged. */
	bool Tick(ACampaignPlayerController& Player, float DeltaSeconds);

private:
	struct FStep
	{
		int32 Line = 0;
		FString Verb, Target, Expect;
		bool bReplay = false; // played again after a restore, to put the card or the army back: not logged
		bool bSweep = false; // one press of a "press-each"
	};
	/** What the game holds and shows at a moment. */
	struct FSeen
	{
		FString Open, Words, Hand, Digest, Holder;
		int64 Stamp = 0;
		int64 Bare = 0; // the same reading with no province named
		int32 Notices = 0; // how many sentences the paper line had been given
	};

	FSeen Look(ACampaignPlayerController& Player, int32 RegionId) const;
	void Act(ACampaignPlayerController& Player, const FStep& Step);
	void Log(ACampaignPlayerController& Player, const FStep& Step);
	void Sweep(ACampaignPlayerController& Player, const FStep& Step);
	bool Press(ACampaignPlayerController& Player, const FString& Words);
	void ActAir(ACampaignPlayerController& Player, const FStep& Step);
	/** (air-wait) True while what the step waits for has not come. */
	bool AirWaiting() const;
	/** (air-wait) The longest a wait runs, in real seconds: 900, or 1800 where the battle's clock runs the raids' slower
	 * pace (AirDesk::Clock::RealPace, row airRealPace), whose x1 takes twice as long to watch (Pearl Harbor 915 s). */
	float AirWaitMost() const;
	/** (an air step) The battle as the picture is taken, for the log's note. */
	FString AirNow() const;
	/** The land battle's field as a step reads it (a land step). */
	struct FLandSeen
	{
		bool bThere = false, bAsk = false, bBack = false, bFilm = false, bCard = false, bNight = false, bSetup = false;
		double Battle = 0.0, Speed = 0.0, Ping = -10.0;
		int32 Hand = 0;
		double Eye[3] = { 0.0, 0.0, 0.0 }, LookAt[3] = { 0.0, 0.0, 0.0 };
		FString Armed, Said, Held; // Held: the units in hand, by number (Tab moves the hand without changing its size)
		bool bOdds = false;
		FString Pointed; // the enemy unit pointed at (land-click enemy), and what an attack on it would cost
	};
	void ActLand(ACampaignPlayerController& Player, const FStep& Step);
	void LandKey(SLandBattleScreen& Screen, const FString& Low);
	void LandClick(SLandBattleScreen& Screen, const FString& Low);
	/** The pointer laid on an enemy unit's name, no button pressed: false where there is none to point at. */
	bool LandPoint(SLandBattleScreen& Screen);
	/** One press of a mouse button on the battle screen, from one point to another (the same point for a click). */
	void LandMouse(SLandBattleScreen& Screen, const FKey& Button, const FVector2D& FromLocal, const FVector2D& ToLocal);
	FLandSeen LandLook() const;
	/** (tc.Map.Trackpad) "wheel", "gesture", "double-click" (Region: the place to double-click). */
	void ActFingers(ACampaignPlayerController& Player, const FStep& Step, int32 Region);
	/** (the same) The eye and the place watched as the picture is taken, for the log's note; sets bFingersDid and bFingersStayed. */
	FString FingersNow(ACampaignPlayerController& Player, const FStep& Step);
	/** (the same) Where a province's middle stands on the screen now, in the viewport's pixels. */
	bool SpotOf(ACampaignPlayerController& Player, int32 Region, FVector2D& OutSpot) const;
	/** (land-wait) True while what the step waits for has not come. */
	bool LandWaiting() const;
	/** (a land step) The field as the picture is taken, and what the step changed, for the log's note. */
	FString LandNow(const FLandSeen& Now) const;

	TArray<FStep> Steps;
	FString Folder;
	double ActBegan = 0.0, LastTickAt = 0.0; // the clock at the press, and at the last frame counted
	int32 LookFrames = 0; // frames let go by after the hook's own reading, before the press
	// What the step's name was found to be, before the press was timed.
	bool bFound = false;
	FString FoundName;
	int32 FoundRegion = INDEX_NONE, FoundSea = INDEX_NONE, FoundCorps = INDEX_NONE, FoundCorpsRegion = INDEX_NONE, FoundFleet = INDEX_NONE, FoundGroup = INDEX_NONE;
	FString StepFolder; // where the step file lies: a saved game named in it is looked for here
	int32 At = 0, Phase = 0, Logged = 0;
	float Clock = 0.0f;
	FSeen Before;
	int32 TargetRegion = INDEX_NONE; // the province the step names, for its holder in the digest
	bool bMissing = false, bMute = false, bError = false, bSaidWhy = false, bStaged = false, bMonth = false;
	bool bWaitSeen = false; // (tc.UI.WorldMoves: the wait of this month's end has its picture)
	bool bMonthWatched = false; // ("end-month	watched": the month's tour is left to play, not skipped a second in)
	FString Note;
	TMap<FString, FString> Saves; // the snapshots, by name
	TArray<FString> FrameButtons; // the buttons that stand on the bare table: a sweep leaves them alone
	TArray<FStep> Context; // the last steps that opened a card or put something in hand: replayed after a sweep's restore
	FString SweepSave;
	TArray<FStep> SweepContext;
	bool bSweepDirty = false;
	// How smooth the step was: how long the order itself held the game, when the first result showed and when the
	// screen last changed (milliseconds from the input), every frame's length, and the game's, the drawing's and the
	// graphics chip's share of a frame.
	double ActMs = 0.0, FirstMs = -1.0, LastMs = -1.0, SinceAct = 0.0;
	TArray<float> Frames;
	// (The design director's 13:31Z ruling, 27 November 2026: a gap in a shared tool, mended at the tool.) Frames is read
	// tick to tick at the step player's own place in the frame, so a long frame whose work falls on both sides of that
	// place is read as two shorter ones (M1-B, March 1942: the speed log's 306 ms frame read 189 ms here). EngineFrames
	// holds the engine's own length of each frame (FApp::GetDeltaTime), which a frame's work cannot split.
	TArray<float> EngineFrames;
	double GameMs = 0.0, DrawMs = 0.0, ChipMs = 0.0;
	FString ShownBefore, ShownLast;
	TArray<FString> Screens; // (a month's end) each screen that came up on the way
	bool bPan = false; // ten seconds of pan and zoom, for the frame rate
	bool bLook = false; // the eye goes to a place and the picture waits for its fine ground ("look-at")
	bool bFilm = false; // (release 2, tc.UI.MomentBanner) the key K has started a banner's film: the picture is taken as it runs
	float LookSettled = 0.0f;
	int32 OnScreen = -1; // (a press) 1 where the whole button lay inside the window, 0 where part of it lay beyond the edge, -1 for no button
	// (an air step) the battle it was given to; what it did; what it waits for; the speed a pause held
	bool bAir = false, bAirDid = false, bAirHandBack = false;
	float AirSettle = 0.3f;
	TWeakObjectPtr<AAirBattle> AirOpen;
	FString AirWait;
	double AirSpeedBefore = 1.0;
	// (a land step) the battle it was given to; what it did; what it waits for; the field as it began; a view key held
	// through the step's settle; what its expect word made of it
	bool bLand = false, bLandDid = false, bLandHandBack = false;
	float LandSettle = 0.8f;
	TWeakObjectPtr<ALandBattle> LandOpen;
	FString LandWait, LandPass;
	FName LandHeld;
	// (land-click enemy) the pointer is held on an enemy unit's name, and whose
	bool bLandPoints = false;
	int32 LandPointed = INDEX_NONE;
	FLandSeen LandBefore;
	// (tc.Map.Trackpad) the pointer's spot, set by point-at, and the place there; a step of the hand's, what it watches and
	// what it found
	FVector2D PointerSpot = FVector2D::ZeroVector;
	bool bPointerSpot = false;
	int32 PointerRegion = INDEX_NONE;
	bool bFingers = false, bFingersDid = false, bFingersStayed = false;
	bool bOptionDid = false; // (press-option: the row's button reads otherwise than before the step)
	FVector EyeFocusBefore = FVector::ZeroVector;
	float EyeZoomBefore = 0.0f, EyeYawBefore = 0.0f, EyeTiltBefore = 0.0f;
	int32 FingersRegion = INDEX_NONE; // the place that should stand at FingersSpot once the eye has settled
	FVector2D FingersSpot = FVector2D::ZeroVector;
	double FingersOffBefore = -1.0;
};
