#pragma once

#include "CoreMinimal.h"
#include "Battle/FieldNotes.h"
#include "Battle/StaffWhisper.h"

/**
 * Field notes' engine side (release 2): the switch, the words file and the player's notebook (FieldNotes.h is the plain
 * part). One notebook for the whole game, read once and written whenever a note is stamped, the first is ever given, a
 * tip seen or the notes turned off: the battle's desk and the campaign's attack card share it.
 *
 * - Shown only with -TheaterFieldNotes on the command line (the ship list's row "fieldnotes", OFF until Brian's Mac and
 *   the UI director pass it).
 * - Kept with the player in Saved/Campaign/field-notes.json, never with a save.
 * - A run (pictures, the playtester's steps, a scripted walk) keeps its own, Saved/Campaign/field-notes-runs.json, and
 *   starts with the notes off, so that no picture of a run that is not about them finds one on the screen:
 *   -TheaterFieldNotesRun starts it as a new general with them on, -TheaterKeepFieldNotes keeps what the last run left.
 *   The player's own notebook is never written by a run.
 */
namespace FieldNotesStore
{
	/** The ship list's word is on. */
	bool FeatureOn();
	/** The words from Content/Data/Battle/field-notes.json, as the battle controls that are on have them (read again only
	 * where one was turned on or off); null where it cannot be read (no notes then). */
	const FieldNotes::Words* Words();
	/** The notebook, read once. */
	FieldNotes::Book& Book();
	/** Notes to be shown at all: the word on, the words read, and the notebook's own switch on. */
	bool Shown();
	/** The notebook written out (a run's to its own file). */
	void Save();
	/** FIRST COMMAND begun: the notes on, and all of them again where every one was done. */
	void ArmAgain();
	/** The Guide's staff notes switched on or off on the campaign map: the field's notes follow it (one paper, one
	 * switch), the done ones kept. */
	void SetOn(bool bOn);
	/** NOTES OFF pressed on a battle's note (the notebook already off): the staff notes are one switch, so the campaign
	 * map's go off too once it asks for its notes again (TakeOffAsked, once). Owed in the notebook itself, so a game quit
	 * from the battle still owes it at the next start. */
	void OffInBattle();
	bool TakeOffAsked();
	/** The practice battle with the staff notes (release 2): the ship list's row "practicenotes" (-TheaterPracticeNotes),
	 * which works only beside the field notes' own row. */
	bool PracticeOn();
	/** The practice card may offer them from the first: the words read, and one was given to him at some time (Book's
	 * bGiven). Asked each frame the card shows, for the battle it opens is where the first is given. */
	bool GivenOne();
	/** STAFF NOTES FROM THE FIRST pressed: the notes from the first again (Book::StartOver), written out; the campaign
	 * map's staff notes owed on (TakeOnAsked, once), the one switch. */
	void StartOver();
	bool TakeOnAsked();
	/** The attack card's tip: its line while it is still to be seen ("" none). Asked each frame the card offers FIGHT IT
	 * YOURSELF: the card it was first shown on keeps it while it stays open; the next card to open finds it seen. */
	FString FightTip();
	/** A live battle he fights himself has begun: the tip has done its work. */
	void FightTipSeen();

	/** The chief of staff's whisper (release 2, StaffWhisper.h): the ship list's row "whisper" (-TheaterStaffWhisper). */
	bool WhisperOn();
	/** Its words, read once from Content/Data/Battle/staff-whispers.json; null where they cannot be read. */
	const StaffWhisper::Words* Whispers();
	/** Whispers to be said at all: the row on, the words read, and the staff notes' one switch on (a run's notebook
	 * starts with it off, as the notes'). */
	bool WhispersShown();
}
