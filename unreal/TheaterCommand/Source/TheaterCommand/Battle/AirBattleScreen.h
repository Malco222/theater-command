#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"
#include "Battle/AirSkyMap.h"
#include "Battle/ScreenRest.h"

class AAirBattle;
struct FAirBattleState;

/**
 * The air battle's screen over the 3D scene (the UI director's words, handoff sections 1, 4, 6 and 8): the top bar
 * (the sides, the card's chance and the chance now, the tug-of-war bar between the two flags, HOW NEAR TO BREAKING
 * OFF), the clock and its tag, the
 * aim slip, the near line, a tag over each formation, the dispatches, the orders strip for the groups in hand, the
 * speed, the staff's question, and the after card with CONTINUE. Everything it writes is AirDesk's; it only draws.
 *
 * Mouse: a left click takes a group of his in hand (shift adds it), a right click orders it (an enemy's tag: attack
 * it; the sky: patrol there), a drag turns the camera, the wheel draws it in and out. A double click on any tag, his
 * or the enemy's, rides behind that squadron (the chase view); in the close view a click on a tag rides that one.
 * Keys: H hold, R break off, C the close view, Space holds the clock or lets it run, 1 to 4 the speeds, Esc answers
 * KEEP FIGHTING (or leaves the close view), Enter CONTINUE; in the close view left and right step from aircraft to
 * aircraft of the squadron ridden, up and down from squadron to squadron.
 *
 * The plainer screen (release 2, the row "flyClearHud"; Brian, 24 December 2026 12:37Z: "making sure the gameplay during
 * the battles is easy and fun"), laid out and keyed as the land battle's (Battle/LandBattleScreen, the row clearhud): the
 * clock's buttons under the clock, what wins the raid and how it stands under the bar, the news at the top left, a card
 * for each of his squadrons at the foot with the orders it can take over it, and a small map of the sky. Its keys: 1 to 9
 * a squadron (Shift adds it), Tab the next, minus and plus the pace, H hold, R break off, L all break off, G stay close,
 * T range ahead, F hunt, C the film view, J lock on, M the map, B the staff; A and D (or left and right) turn the view, W
 * and S (or up and down) bring it nearer and take it farther. Off, the screen is the older one to the last piece drawn.
 */
class SAirBattleScreen : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SAirBattleScreen) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AAirBattle>, Battle)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1600.0, 1000.0); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual void OnMouseLeave(const FPointerEvent& Event) override;
	virtual void OnFocusLost(const FFocusEvent& Event) override;
	virtual FCursorReply OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const override;
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	TWeakObjectPtr<AAirBattle> Battle;
	/** The buttons as last drawn (local units), each with what it does. */
	struct FButton
	{
		FSlateRect Rect;
		FString Action;
	};
	mutable TArray<FButton> Buttons;
	/** The flags at the ends of the tug-of-war bar, by nation, made once each from the table's own pictures. */
	mutable TMap<FString, TSharedPtr<struct FSlateBrush>> FlagBrushes;
	FVector2D PressedAt = FVector2D::ZeroVector;
	FVector2D HandAt = FVector2D(-1.0, -1.0); // (where the pointer last was as his hand moved it: AAirBattle::HandMoved)
	bool bDragging = false;
	bool bLeftDown = false;
	double SpeedBefore = 1.0;

	/** A point of the widget (local units) in the viewport's pixels, where the scene's tags are placed. */
	FVector2D ToPixels(const FGeometry& Geometry, const FVector2D& Local) const;
	FVector2D ToLocal(const FGeometry& Geometry, const FVector2D& Pixels) const;
	const FButton* ButtonAt(const FVector2D& Local) const;
	void Do(const FString& Action);

	// ---- The plainer screen (the row "flyClearHud", read as the battle opens). ----
	bool bClear = false;
	/** The map of the sky folded away (M); the pointer in local units, (-1, -1) off the screen; the view's keys held. */
	bool bMapFolded = false;
	/** Whether he has sent fighters somewhere with the right button yet: until then the foot says that he can. */
	bool bPointed = false;
	FVector2D HoverAt = FVector2D(-1.0, -1.0);
	/** Where the pointer was when it last really moved, and the clock then (the screen's own, that runs on while the battle is
	 * paused): what it rests on says what it is for a few seconds only (AirHudWords::HintShown). A press ends it at once. */
	FVector2D RestedAt = FVector2D(-1.0, -1.0);
	double RestedFrom = -1.0e9;
	uint32 ViewKeys = 0;
	/** (Release 2, the row stepback, read as the battle opens; ScreenRest.h) His screen steps aside while he only watches: how
	 * long he has touched nothing, whether he has since the last frame, and what is left of the screen's inks, 0 to 1. What
	 * matters most now and its key (PaintMoment) stay, and so do the questions and the result's card. */
	bool bStepBack = false;
	ScreenRest::Rest Rest;
	bool bTouched = false;
	float Stays() const { return static_cast<float>(1.0 - Rest.Away()); }
	/** Whether it may: the fight is on, and nothing on the screen waits for him. */
	bool MayStepBack(const FAirBattleState& S) const;
	/** The map of the sky as last drawn: its box (local units; no width: none), and the board in it, the raid flying from
	 * its left to its right (AirSkyMap.h). */
	struct FSkyMap : AirSkyMap::Frame
	{
		bool Holds(const FVector2D& At) const { return AirSkyMap::Frame::Holds(At.X, At.Y); }
	};
	mutable FSkyMap SkyMap;
	/** (Release 2, the row flySkyZoom, read as the battle opens) The map draws closer to the fight: the look it has come to,
	 * in which battle and when, and what it is fitted to. */
	bool bSkyZoom = false;
	/** (Release 2, the row flyAllFighters, read as the battle opens) The key 0 takes all his fighters. */
	bool bAllFighters = false;
	/** (Release 2, the row flyWingCards, read as the battle opens) In a big raid the squadrons of one formation share a card,
	 * its number and its name in the sky (Battle/AirWings). */
	bool bWingCards = false;
	/** (Release 2, the row flyNextMoment, read as the battle opens) A plate says what matters most now, N goes there. */
	bool bNextMoment = false;
	mutable AirSkyMap::Frame MapLook;
	mutable AirSkyMap::Aim MapAim;
	mutable const void* MapLookOf = nullptr;
	mutable double MapLookAt = 0.0;
	/** The land under the board on the map, as runs of it (x, y, width in the map's own units), made once a battle, and
	 * again as the map draws closer. */
	mutable TArray<FVector> MapLand;
	mutable const void* MapLandOf = nullptr;
	mutable AirSkyMap::Frame MapLandAt;
	/** Where the foot of the screen begins, and the column at its right: no tag, line or note goes there. */
	struct FFoot
	{
		double Top = 0.0, ColumnLeft = 0.0, ColumnTop = 0.0;
	};
	/** (Release 2, the row flyFirstOrders) The opening film's one button, SEND YOUR FIGHTERS HIGH, on the picture's lower edge
	 * (BandTop: where the film's black begins under it); its box as last drawn, no size where there is none. */
	void PaintFirstWord(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, const FAirBattleState& S, double BandTop) const;
	/** What an order would do to the fighters in hand (the rows flyFirstOrders and flyOrderWords); empty: the button's own sentence stands. */
	FString OrderSays(const FAirBattleState& S, const FString& Action) const;
	mutable FSlateRect FirstWordAt = FSlateRect(0.0f, 0.0f, 0.0f, 0.0f);
	/** (The plainer screen) Which page of his squadrons' cards the foot shows, where three rows cannot hold them all. */
	mutable int32 CardPage = 0;
	/** The top bar's name, clock and buttons. */
	void PaintTop(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, const FAirBattleState& S) const;
	/** The line that wins the raid's countdown and how the raid stands, on a plate under the bar: its box. */
	FSlateRect PaintStanding(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, const FAirBattleState& S) const;
	/** Under that plate, what matters most now and the key that goes there (bNextMoment): the box of both. */
	FSlateRect PaintMoment(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, const FAirBattleState& S, const FSlateRect& Under) const;
	/** The cards of his squadrons, the orders the ones in hand can take, the views, the map and the staff. */
	FFoot PaintFoot(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, const FAirBattleState& S) const;
	/** The look the map of the sky has now: the whole board, or with bSkyZoom on its way to the fight. */
	AirSkyMap::Frame SkyMapNow(const FAirBattleState& S, double X, double Y, double Wd, double Ht) const;
	void PaintSkyMap(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, const FAirBattleState& S) const;
	/** What the button, card or bar under the pointer is for, in a sentence on paper beside it. */
	void PaintHint(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, const FAirBattleState& S) const;
	/** The card at place K taken: its squadron, or all of its formation's (the row flyWingCards). */
	void TakeCard(int32 K, bool bAdd);
	/** The plainer screen's own keys: true when the key was one of them. */
	bool ClearKey(const FKeyEvent& Event, const FAirBattleState& S);
	/** One step slower or faster through ×½, ×1, ×2 and ×4: the minus and plus keys, and their buttons. */
	void StepPace(bool bFaster);
};
