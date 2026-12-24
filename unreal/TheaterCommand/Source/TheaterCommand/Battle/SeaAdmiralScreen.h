#pragma once

#include "Battle/SeaAdmiral.h"
#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SLeafWidget.h"

class ASeaBattle;
class UTexture2D;

/**
 * The live sea battle's screen (release 2, the row "seacommand"; Battle/SEA-LIVE.md): it draws the list the desk lays out
 * (Battle/SeaAdmiral, Battle/SeaAdmiralPaint) and passes his keys, clicks, drags, wheel and trackpad to the desk; what
 * the desk does not take goes to the scene's free eye (ASeaBattle's FreeKey, FreeWheel and FreeGesture), and what neither
 * takes stays unhandled. It knows nothing of the battle and says no word of its own.
 *
 * It asks two things of ASeaBattle beside the free eye's calls: `SeaAdmiral::Desk* Admiral()` (null: nothing is drawn or
 * taken) and `UTexture2D* AdmiralFlag(int32 Which)` (0 his, 1 the enemy's; null: the country's word is drawn instead).
 */
class SSeaAdmiralScreen : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSeaAdmiralScreen) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ASeaBattle>, Battle)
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
	SeaAdmiral::Desk* Desk() const;
	TWeakObjectPtr<ASeaBattle> Battle;
	/** The middle button is sliding the view. */
	bool bSliding = false;
	/** The desk's words as the engine's strings, by the word's number; dropped when the desk forgets its own. */
	mutable TArray<FString> Said;
	mutable int32 SaidTurn = -1;
	mutable FSlateBrush FlagBrush[2];
	mutable TWeakObjectPtr<UTexture2D> FlagCloth[2];
	/** The pointer's form as last painted (SeaAdmiral::Sheet::Pointer). */
	mutable int32 Pointer = 0;
};
