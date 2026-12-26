#pragma once

#include "Battle/ConvoyDesk.h"
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "InputCoreTypes.h"
#include "Widgets/SLeafWidget.h"

/**
 * What the convoy night's screen asks of the scene that shows the night (the sea battle's actor, or whatever holds the
 * desk): the desk itself, and the camera's calls for what the desk does not take. Each may be left empty.
 */
struct FConvoyDeskHost
{
	/** The night's desk; null: nothing is drawn or taken (no night is up). */
	TFunction<ConvoyDesk::Desk*()> Desk;
	/** A key the desk left (every key but Space, Tab, Esc, Enter, 1, 2 and 4, and those too where it has no use for
	 * them): the camera's, W A S D, the arrows, Q, E, U. True: taken. */
	TFunction<bool(const FKey& Key, bool bDown, bool bShift, bool bRepeat, bool bChord)> FreeKey;
	/** The keys went elsewhere: nothing stays held. */
	TFunction<void()> FreeLetGoKeys;
	/** A slide (shares of the screen, right and up), a zoom (notches) and a turn, as ASeaBattle::FreeGesture's. */
	TFunction<void(double Right, double Up, double Zoom, double Turn)> FreeGesture;
	/** The wheel where the desk had no use for it. */
	TFunction<void(double Notches)> FreeWheel;
};

/**
 * The convoy night's screen (release 2, the campaign's flag convoyBattle; Battle/ConvoyDesk.h): the twin of the live sea
 * battle's (SSeaAdmiralScreen). It draws the list the desk lays out (SeaAdmiralPaint's) and passes his keys, clicks, wheel
 * and trackpad to the desk; what the desk does not take goes to the scene's camera through the host's calls, and what
 * neither takes stays unhandled. It knows nothing of the night and says no word of its own.
 *
 * The scene owns the frame: Take, See (with the picture's Lens, or an empty one under water), TakeOrders, TakeSpeed and
 * the rest (ConvoyDesk.h). This screen only gives the desk its room and its font measure and paints.
 *
 * Written beside SSeaAdmiralScreen and not compiled with the engine by its author (the cloud's test build after the
 * join does that); the desk under it is checked without the engine by Tools/convoy_desk/run.sh.
 */
class SConvoyDeskScreen : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SConvoyDeskScreen) {}
		SLATE_ARGUMENT(FConvoyDeskHost, Host)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1600.0, 1000.0); }
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnTouchGesture(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FCursorReply OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const override;
	virtual void OnMouseLeave(const FPointerEvent& Event) override;
	virtual void OnMouseCaptureLost(const FCaptureLostEvent& Event) override;
	virtual void OnFocusLost(const FFocusEvent& Event) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const override;

private:
	ConvoyDesk::Desk* Desk() const;
	/** A press of any button: the desk's, or the middle's slide. */
	FReply Press(const FGeometry& Geometry, const FPointerEvent& Event);
	/** Slate's own face of a size, kept: asked once for each size and weight. */
	const FSlateFontInfo& FaceOf(int32 Size, bool bBold) const;
	/** The desk's words by number as the engine's string, turned once. */
	const FString& SaidOf(const SeaAdmiral::Sheet& Page, int32 Word) const;
	FConvoyDeskHost Host;
	/** The buttons held down here: 1 left, 2 right, 4 the middle (it slides the view). The mouse is kept while any is. */
	uint32 Held = 0u;
	/** Where the middle button's slide last stood, in the screen's own units. */
	FVector2D SlidAt = FVector2D::ZeroVector;
	/** The desk's words as the engine's strings, by the word's number; dropped when the desk forgets its own. */
	mutable TArray<FString> Said;
	mutable int32 SaidTurn = -1;
	/** By size, and size + 100 for the bold. */
	mutable TMap<int32, FSlateFontInfo> Faces;
	/** One line's points on their way to the engine (its room kept). */
	mutable TArray<FVector2D> Stroke;
	/** The pointer's form as last painted (SeaAdmiral::Sheet::Pointer: 0 the arrow, 1 the hand, 2 the cross). */
	mutable int32 Pointer = 0;
};
