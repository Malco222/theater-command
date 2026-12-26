#pragma once

// How the war the game keeps by itself is put onto the disk (Release 2; the playtester who tries to break the game, 26
// December 2026, finds 1 and 2). Quitting and opening the menu wrote straight over campaign.json: on a full disk, or
// where the game was stopped part way, the file was cut, the rules read no cut file, and the war was gone.
//
// Now every save is written beside the last one, and takes its place only when it is wholly there; and the save of the
// month before is kept as a second file, which CONTINUE opens where the first will not. Nothing of the engine's is in
// this file, so that Tools/save_keeping/save_test.cpp can try it on a disk that fills up, and on a game that stops, at
// every step of it.

namespace SaveKeeping
{
	/** The files of one map's war: the save itself, the one being written beside it, the one before it, and one that would not open. */
	template <typename TName>
	struct TFiles
	{
		TName Save, Beside, Before, Damaged;
	};

	/**
	 * Puts a war onto the disk. False where it could not be written: then the last save is as it was, or (where the new
	 * one could not be moved into its place) the new one stands whole beside it. bKeepBefore: the save being replaced
	 * is an earlier month's and is kept as the one before. bDamaged: the save being replaced would not open, so it is
	 * put aside under a name of its own, and never over the good one before it.
	 *
	 * TDisk: bool Write(Name, Text), which says whether every byte was written; bool Move(To, From), over what is
	 * there; void Remove(Name).
	 */
	template <typename TDisk, typename TName, typename TText>
	bool Put(TDisk& Disk, const TFiles<TName>& Files, const TText& Text, bool bKeepBefore, bool bDamaged)
	{
		if (!Disk.Write(Files.Beside, Text))
		{
			Disk.Remove(Files.Beside); // (cut: it is no use to anyone, and on a full disk its room is wanted)
			return false;
		}
		if (bDamaged)
		{
			Disk.Move(Files.Damaged, Files.Save);
		}
		else if (bKeepBefore)
		{
			Disk.Move(Files.Before, Files.Save);
		}
		if (Disk.Move(Files.Save, Files.Beside))
		{
			return true;
		}
		// It is whole, but could not be put in its place: written where it belongs, and the one beside it goes only then.
		if (!Disk.Write(Files.Save, Text))
		{
			return false;
		}
		Disk.Remove(Files.Beside);
		return true;
	}

	/** The files in the order CONTINUE tries them: the save, the one beside it (a game stopped between two steps of Put), the one before. */
	constexpr int Tries = 3;
	template <typename TName>
	const TName& Try(const TFiles<TName>& Files, int At)
	{
		return At <= 0 ? Files.Save : At == 1 ? Files.Beside : Files.Before;
	}
}
