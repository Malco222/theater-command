// Theater Command: an original WW2 strategy game. Personal, non-commercial.

#pragma once

#include "CoreMinimal.h"
#include "Layout/ArrangedWidget.h"
#include "Templates/Function.h"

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
	 * frame, after the frame's menus are laid out and before they are drawn (from Root's own Tick).
	 */
	void Hold(SWidget& Root, float LayoutScale, TFunctionRef<void(const TSet<TSharedRef<SWidget>>&, TMap<TSharedRef<SWidget>, FArrangedWidget>&)> FindGeometries);
}
