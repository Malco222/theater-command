#pragma once

#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"
#include "UObject/WeakObjectPtrTemplates.h"

class ACampaignPlayerController;
class SWidget;

/**
 * (Release 2, row warmeeting: war meetings and messages to allies. Brian, 25 December 2026: "host a meeting with your
 * allies", "debate how you want to attack and fight and who will do what", "send messages to your allies".)
 *
 * The engine's side of the war table. What it says is the rules' (TC.warTable, Rules/war-table.ts), and how it looks is
 * Campaign/WarTableLook's, plain C++ that Tools/war_table draws and checks without Unreal. This file asks the rules for
 * each press, paints the look's list in Slate over the whole screen, holds the plans' arrows to their places on the map
 * and answers the pointer.
 *
 * While the table is open the rest of the frame is put away (the map's own lettering stays), and the map under it can be
 * dragged and zoomed and its places pressed. A paper, a page or an announcement that opens over it hides it, and it is
 * there again when that is closed. With the rule off nothing opens it: no door to it is shown, and nothing is asked.
 *
 * Every function here is called on the game thread. The hooks in the files of others are one line each, marked
 * "war table hook".
 */
namespace WarTable
{
	/** The whole screen's layer (the HUD's root, over its scaled frame): collapsed while the table is not open. */
	TSharedRef<SWidget> MakeTable(const TWeakObjectPtr<ACampaignPlayerController>& Player);

	/** True while the table has the screen: it was opened, and no paper, page or announcement lies over it. */
	bool IsOpen(const ACampaignPlayerController* Player);

	/** True while the pointer is on one of the table's panels (their lists keep their wheel). */
	bool HoldsPointer(const ACampaignPlayerController* Player);

	/** One press on the table ("table:meet", "table:word:UK" ...): asks the rules, and shows what they answer. */
	void Press(ACampaignPlayerController* Player, const FString& Act);

	/**
	 * A step file's press ("press", CampaignStepPlayer): by the words on the open table, or by an act as Press takes it. False
	 * where nothing on it carries them or it is dim, and Why says which.
	 */
	bool PressWords(ACampaignPlayerController* Player, const FString& Words, FString& Why);

	/** Esc's turn: a step back in the meeting, else the table is left. False where it is not open. */
	bool StepBack(ACampaignPlayerController* Player);

	/** A war begun or read in: the table of the war before is forgotten. */
	void EnterWar();
}
