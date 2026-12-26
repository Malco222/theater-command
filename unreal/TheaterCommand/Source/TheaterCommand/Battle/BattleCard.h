#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

/**
 * The title card a battle opens behind (tc.Speed.BattleCard, off as it comes): black, the battle's name and its date as a
 * war film gives them, a thin brass rule between, and one small line at the foot that says what the wait is for. The air
 * battle's own opening (AirBattleScreen's curtain) in a widget of its own, so that it can stand in the window before the
 * battle's screen is made. It only draws; when it goes up and comes down is the battle's (LandBattleCard.cpp).
 *
 * While it stands it takes the mouse, so that no click reaches the campaign's map or the field behind it; a click gives
 * the keys to the battle's screen (SetKeeper), where Slate would give them to the window.
 */
class SBattleCard : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SBattleCard) {}
		SLATE_ARGUMENT(FString, Title)
		SLATE_ARGUMENT(FString, Date)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	/** The small line at the foot; empty: none. */
	void SetNote(const FString& Words);
	/** How much of the card is left: 1 whole, 0 gone. Under 1 the mouse goes through it. */
	void SetLeft(double Share);
	/** The widget that keeps the keys while the card is clicked. */
	void SetKeeper(const TSharedPtr<SWidget>& Widget) { Keeper = Widget; }

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1600.0, 1000.0); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnTouchGesture(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	FReply Taken() const;

	FString Title, Date, Note;
	double Left = 1.0;
	TWeakPtr<SWidget> Keeper;
};
