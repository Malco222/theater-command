// Theater Command: an original WW2 strategy game. Personal, non-commercial.

#pragma once

#include "CoreMinimal.h"
#include "Layout/ArrangedWidget.h"
#include "Templates/Function.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"

class SWidget;

/**
 * (Release 2, 10 December 2026, for Brian's "when picking a faction, the screen would jump around a lot. Every time you
 * clicked to the next faction in the menu ... Make sure this is fixed throughout the game in all the menus.")
 *
 * Slate measures a line that folds by itself (AutoWrapText) and a box of buttons that folds into rows by itself (a wrap
 * box that takes its width from where it stands) only once it has been drawn. A menu laid out afresh after a click is
 * all new lines and new boxes: on its first frame each line stands unfolded on one line and each box of buttons stands
 * a hundred units wide, one or two buttons to a row, and on the next frames they fold, and all under them (or, in a
 * board that stands on the screen's foot, all above them) jumps. And a menu laid out while the frame is being drawn, as
 * the overlay lays out its menus, has not been measured at all, and is drawn that frame squeezed to nothing. The release
 * 1.5 cure (Folding, in CampaignHUD.cpp) mended thirty lines of the start screen by hand; this mends every line and box
 * of buttons in the whole overlay, the in-war menus and boards included, without a list to keep.
 *
 * Once a frame, after the overlay has laid its menus out and before it is drawn, it looks over the overlay. Where anything
 * is new and not yet measured, the overlay is measured again; where a new line folds by itself, or a new box folds its
 * buttons by its own width, the overlay is laid out on paper to find the width each will be drawn at, each is told that
 * width, and the overlay is measured once more: so a menu is drawn folded right on its very first frame. Once a line has
 * been drawn, Slate folds it at its own width, as before.
 */
namespace SteadyLayout
{
	/**
	 * Takes up every new line and box of buttons under Root, as above. LayoutScale is the scale Root was measured at (its
	 * prepass scale); FindGeometries lays Root out as it is drawn this frame and finds where the given widgets stand (Root's
	 * own FindChildGeometries with its geometry this frame: Slate lets only the widget itself call it). Call it once a
	 * frame, after the frame's menus are laid out and before they are drawn (from Root's own Tick). Says whether Root was
	 * measured again.
	 */
	bool Hold(SWidget& Root, float LayoutScale, TFunctionRef<void(const TSet<TSharedRef<SWidget>>&, TMap<TSharedRef<SWidget>, FArrangedWidget>&)> FindGeometries);
}

/**
 * (Release 2, 10 December 2026, as above.) A panel placed by where others stand, or holding a list that is scrolled to
 * fit, can still stand a frame or two out of its place on the frame it opens, while it finds where it goes. A panel that
 * opens is drawn unseen for its first two frames (a thirtieth of a second, too short to see as a wait), and comes into
 * sight on its third, where it stays: so it never shows out of its place. Panels that stay open, and changes inside an
 * open panel, are drawn as before.
 */
namespace SteadyLayout
{
	/** Frames a panel that opens is drawn unseen. */
	constexpr uint64 VeilFrames = 2;

	/** Whether Widget was drawn unseen, as a panel just opened, in the last frame drawn (for the layout watch). */
	bool IsVeiled(const SWidget& Widget);

	/** (for the veils) The frame's drawing has begun; and Widget is drawn unseen in it. */
	void BeginVeils();
	void MarkVeiled(const SWidget& Widget);
}

/** An overlay whose panels, each a slot, are drawn unseen for their first frames after they open: see above. */
class SVeilOverlay : public SOverlay
{
public:
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	mutable TMap<const SWidget*, uint64> Shown; // (each panel shown last frame, and the frame its veil ends)
	mutable bool bStarted = false;
};

/** One panel drawn unseen for its first frames after it opens (it, or its place, comes into sight): see above. */
class SVeil : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SVeil) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	mutable bool bWasShown = false;
	mutable bool bStarted = false;
	mutable uint64 LastDrawn = 0;
	mutable uint64 Until = 0;
};

/**
 * (Release 2, 22 December 2026, tc.Speed.CalmMenus: the start screen cost the game 17 to 28 ms of its own thread every
 * frame, in every sitting of Brian's logs since 20 November, where the whole map's screen costs under one, and held the
 * Mac at heavy heat before a war was begun.) A scale box that only ever draws its content smaller, to fit, as
 * SScaleBox's ScaleToFit with DownOnly: the same scale, the same place, the same letters.
 *
 * Unreal's own finds its scale afresh every frame: it measures everything in it at full size, works the scale out, and
 * measures everything again at that scale. A line of text keeps its shaping only for the scale it was last measured at.
 * So wherever the content is drawn even a hair smaller (the start card stands at 0.98 in Brian's window, ONE BATTLE at
 * 0.95) every line in it was shaped and folded twice a frame, for a picture that had not changed. This one keeps the
 * scale it found while the room it is given, the scale it stands in and its content's size stay as they were, and
 * measures its content once, at that scale; anything that changes one of them has the scale found afresh in that same
 * frame, as Unreal's box finds it.
 */
class SFitBox : public SScaleBox
{
public:
	SLATE_BEGIN_ARGS(SFitBox) : _HAlign(HAlign_Center), _VAlign(VAlign_Center) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_ARGUMENT(EHorizontalAlignment, HAlign)
		SLATE_ARGUMENT(EVerticalAlignment, VAlign)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

protected:
	virtual bool CustomPrepass(float LayoutScaleMultiplier) override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
	bool bFound = false; // (its scale has been found, for the three below)
	float FoundScale = 0.0f; // (the scale it stood in)
	FVector2D FoundRoom = FVector2D::ZeroVector; // (the room it was given when last drawn)
	mutable FVector2D FoundSize = FVector2D::ZeroVector; // (its content's size, measured at the scale found)
};
