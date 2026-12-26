#pragma once

#include "Battle/LandFold.h"
#include "Battle/LandTags.h"
#include "CoreMinimal.h"
#include "Battle/LandFieldMap.h"
#include "Battle/LandHudWords.h"
#include "Battle/LandReplay.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SLeafWidget.h"

class ALandBattle;

/**
 * The ground battle's screen over the 3D scene: the top bar (the battle's name, place and date; the tug-of-war bar with
 * each nation's flag at its end, the player's on the left, brass meeting slate at the knot, a pale mark at the middle;
 * HOW NEAR TO BREAKING OFF under it; the clock), the battle's dispatches as it speaks them, the speed, and the after
 * card with CONTINUE. The look is the UI director's (the release 1 card's bar, moving: her ruling of 21 November
 * 14:47Z); the words and the knot are LandDesk's. It only draws.
 *
 * Keys: Space holds the clock or lets it run, 1 to 4 the speeds, C cuts to a new shot, H holds this shot, Enter
 * CONTINUE. A drag looks a little aside; let go, the camera comes back to its shot.
 *
 * A live battle with a side of the player's own (release 2) is his to command: the general's screen over the same
 * bar, each block's paper tag on its brass stalk, his orders' routes, his units' cards along the bottom and the order
 * bar (ALandBattle's LandBattleCommand.cpp says where and what; this draws it and hands it his pointer and keys). Keys
 * there: Space pauses (orders still go), 1 2 3 life, twice, four times, H hold, R fall back, Tab his next unit, C the
 * film (this screen as before), Esc the map again or his hand put down. His view (LandGeneralEye): W A S D or the arrows
 * move it, Q E turn it, the wheel or a pinch zooms, a two-finger slide or the middle button drags the ground, the
 * pointer at the screen's edge moves it, a double click on the ground glides there, a unit's card clicked twice follows
 * that unit. Its tilt is his too (Brian, 24 November): Shift with W or S (or the up and down arrows), or Option (Alt)
 * with a two-finger slide or the middle drag (up and down tilt, across turns), tilts it from the usual angle to almost
 * straight down, kept as he zooms; O or TOP VIEW looks straight down on the field from about 100 m up, and again goes
 * back as it was.
 *
 * The map of the field in the corner (release 2, its own Options row; Brian, 26 November 2026): at the bottom right, the
 * field small with his units, the enemy he can see and the outline of what his view sees. A click on it glides his view
 * there, a drag moves the view with the pointer, M folds it away and brings it back (LandFieldMap says where it stands
 * and what falls where; the UI director's marks of 26 November 2026, 03:51Z).
 */
class SLandBattleScreen : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SLandBattleScreen) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ALandBattle>, Battle)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1600.0, 1000.0); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnTouchGesture(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void OnMouseLeave(const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual void OnFocusLost(const FFocusEvent& Event) override;
	virtual FCursorReply OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const override;

	/** The share of the screen's height the top bar takes (its brass line too), as last drawn: the dark read leaves those
	 * rows out, so it reads the picture under the words (the art director's 30% is read on the picture alone). */
	double TopShare() const { return LastTopShare; }
	/** The walk's click on a button by what it does: true when that button was on his screen as last painted (and it is
	 * then pressed just as his click would press it), false when it was not drawn. */
	bool PressDrawn(const FString& Action);

private:
	/** (the Mac's step player, a development tool: it finds a button's place by what it does, to click it as his hand
	 * would. It only reads the buttons as last painted; the clicks go through Slate to this screen's own handlers.) */
	friend class FStepPlayer;
	TWeakObjectPtr<ALandBattle> Battle;
	struct FButton
	{
		FSlateRect Rect;
		FString Action;
	};
	mutable TArray<FButton> Buttons;
	mutable double LastTopShare = 0.0;
	/** The day in numbers on the after card (release 2, the row "clearhud"), read once as the card comes up. */
	mutable LandHudWords::Day Today;
	mutable bool bDayRead = false;
	/** (Camera specials, release 2) The earned name carded on the picture (the pose's Card, a block id; -1 none) and the
	 * real second it came up, for its fade. */
	mutable int32 CardUp = -1;
	mutable double CardSince = 0.0;
	/** The tags as drawn this frame, for a click on one (local units). */
	struct FTagBox
	{
		FSlateRect Rect;
		int32 Block = -1;
	};
	mutable TArray<FTagBox> TagBoxes;
	/** One plate for a corps whose units' names would crowd his screen (release 2, the row "corpsnames"; LandFold.h): which
	 * units stand under which corps' name from one frame to the next, the plates as drawn this frame for a click on one,
	 * and the one under his pointer (an index into them, -1 none), which reads out who stands under it. */
	struct FFoldBox
	{
		FSlateRect Rect;
		bool bMine = true;
		std::vector<int> Blocks;
	};
	mutable LandFold::Book Folds;
	mutable TArray<FFoldBox> FoldBoxes;
	mutable int32 HoverCorps = -1;
	/** Each name's own room on his screen (release 2, the trial word "tagroom"; LandTags.h): whether it is on, the names'
	 * places from one frame to the next, the real second they were last laid, and the dispatches' plates this frame. */
	bool bTagRoom = false;
	mutable LandTags::Layout Tags;
	mutable double TagsAt = -1.0;
	/** The real second his names were first laid since his screen came up (-1 while it is away). */
	mutable double TagsFrom = -1.0;
	/** Where his pointer was last painted, and the real second it last moved: its words go when it is left lying. */
	mutable double PointerWasX = -1.0, PointerWasY = -1.0, PointerMoved = 0.0;
	mutable TArray<FSlateRect> NewsBoxes;
	/** The staff note as last drawn; empty with none up. */
	mutable FSlateRect NoteBox;
	/** The general's mouse button held (-1 none): his drags are his, not the camera's look aside. */
	int32 GeneralHeld = -1;
	/** His view's keys held (W A S D and the arrows, Q E), a bit each; and the middle button sliding the view. */
	uint32 ViewKeys = 0;
	bool bSliding = false;
	/** The block under the pointer (a tag or one of his cards; -1 none), and where the pointer is (local units): its
	 * plate names what it belongs to, its real men and the drawing ratio. */
	mutable int32 HoverBlock = -1;
	FVector2D HoverAt = FVector2D(-1.0, -1.0);
	/** Where the pointer was when it last really moved, and the clock then (the screen's own, that runs on while the battle is
	 * paused): what it rests on says what it is for a few seconds only (LandHudWords::HintShown). A press ends it at once. */
	FVector2D RestedAt = FVector2D(-1.0, -1.0);
	double RestedFrom = -1.0e9;
	/** How plainly a sentence so long under the pointer still shows, 1 to 0. */
	float HintShown(const FString& Says) const;
	/** The view's keys held handed to the scene (and let go of all at once when the screen loses the keyboard). */
	void HandViewKeys();
	/** The film in a corner's picture (release 2, -TheaterLandCorner), as a brush. */
	mutable FSlateBrush CornerBrush;
	/** The two flags' brushes, made once their pictures are there. */
	mutable FSlateBrush FlagBrush[2];
	mutable bool bFlagMade[2] = { false, false };
	/** His cards' row, scrolled (the first card shown) where more units than fit: the row never wraps (the UI director,
	 * 22 November 18:26Z); kept in range by the painting. */
	mutable int32 CardFirst = 0;
	/** How many cards an arrow turns the row (one; a row full on the plainer screen where the army fills more than two
	 * rows), and the mark of the units in hand when the row was last painted (-1 none), so that a change of them can
	 * bring a card into view once: both set by the painting. */
	mutable int32 CardStep = 1;
	mutable int32 CardHand = -1;
	/** The clock's and the camera's buttons (PAUSE, x1, x2, x4, FILM) stand in the top bar beside the clock where it has
	 * the room, else at the foot's right end: worked out each frame before his screen is painted. */
	mutable bool bControlsOnTop = false;
	/** What is left of his screen while the battle's first shot is filmed (FLandBattleState::ScreenAway): 1, all of it. */
	mutable float ShotSeen = 1.0f;
	/** The map of the field (release 2): where it stands as last painted (not Valid() while it is folded, the row is off or
	 * his screen is not up), its ground painted small and what that was made from (so it is made once, not each frame),
	 * folded away by M, and the left button held on it (his view goes with the pointer). */
	mutable LandFieldMap::Frame MapFrame;
	mutable LandFieldMap::Painted MapPaint;
	mutable uint64 MapPaintOf = 0;
	bool bMapFolded = false;
	bool bMapHeld = false;
	bool bDragging = false;
	double SpeedBefore = 1.0;

	/** He has moved the pointer, pressed or turned something (release 2, the row `stepback`: his screen comes back). */
	void Touched();
	const FButton* ButtonAt(const FVector2D& Local) const;
	void Do(const FString& Action);
	/** The pace a step slower or faster than the one now (0: held), through x1, x2 and x4. */
	double PaceStepped(double SpeedNow, int32 Step) const;
	/** The general's screen is up (a live battle of his, the film not holding the camera). */
	bool IsGeneral() const;
	/** The viewport's pixels from this widget's own units, and back. */
	FVector2D ToPixels(const FGeometry& Geometry, const FVector2D& Local) const;
	FVector2D ToLocal(const FGeometry& Geometry, const FVector2D& Pixels) const;
	int32 TagUnder(const FVector2D& Local) const;
	/** The corps' plate under a place on the screen as drawn this frame: an index into FoldBoxes, -1 none. */
	int32 CorpsUnder(const FVector2D& Local) const;
	/** The unit a press there means: the one whose tag is there, or, on a corps' plate, the unit under it nearest those he
	 * holds (-1 none). */
	int32 PlateUnder(const FVector2D& Local) const;
	/** The general's tags, routes, drags, cards and order bar; the height his cards take at the bottom. */
	double PaintGeneral(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;
	/** Field notes (release 2, FieldNotes.h): the note up, its buttons (LATER or CLOSE, NOTES OFF, the paper itself) and
	 * the brass corners round what it points at. Painted after the rest of his screen, so the buttons it points at are
	 * known. */
	void PaintFieldNote(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId, double BarH) const;
	/** The replay map (release 2, LandReplay.h), open over the after card: the field from above, the blocks where the
	 * battle had them at the time its 20 seconds have reached, the ways they went, its clock, its key, AGAIN and CLOSE. */
	void PaintReplay(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;
	/** A field as a staff map draws it (LandReplay.h), laid into its box: the ground, and the blocks where they stand at a
	 * battle time with the ways they went. KnownFrom below 0, the replay map's: the whole way of every block, one not yet
	 * found as its outline. From 0 up, a battle still being fought: only what his side sees now, and the ways since then. */
	void PaintStaffMap(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId, const LandReplay::Map& M, const LandReplay::Fit& Fit, double T, double KnownFrom, float Fade) const;
	/** A quiet stretch passed over (release 2, the row `nextmoment`; LandMoments.h): the whole screen a staff map coming up
	 * out of the dark, both armies closing on it as far as his side sees them, and the place it has come to ringed. */
	void PaintPass(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;
	/** Which note the home was chosen for (-2 none yet), when, and whether it stands at the right edge. */
	mutable int32 NoteShown = -2;
	mutable double NoteSince = 0.0;
	mutable bool bNoteRight = false;
};
