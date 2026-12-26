#pragma once

// An opening the player's chief of staff points out while he commands (release 2, the land rule row `opening`): SEND THE
// 4TH ARMORED AT THE 102ND PANZER, why, and one key, Y, that gives the order. The rules think it through in their thread's
// spare time (TC.landCounsel, src/battle/land/counsel.ts) and tell it in one line; this reads the line, says it in plain
// words and knows how long it stands. Plain C++, no engine: LandLive.cpp asks, LandBattleOpening.cpp hands it on and takes
// the key, SLandBattleScreen draws it, Tools/land_live/opening.sh holds it.
//
// Like the aide at a general's elbow with one finger on the map: "There, sir. Now." The general nods, or does not.

#include <string>

namespace LandOpening
{
	/** What makes it one. */
	enum class Why { Wavering, Flank, Held, Apart, Near };

	struct Read
	{
		/** Which one it is in this battle, from 1; from when until when it is offered, battle seconds. */
		int N = 0;
		double From = 0.0, Until = 0.0;
		/** His unit, the enemy it should attack, and his other unit that is on that enemy (-1 none). */
		int Unit = -1, Target = -1, By = -1;
		Why Because = Why::Near;
		/** What his own pointer would say of it (the rules' last word in the note): "IN YOUR FAVOR", "ABOUT EVEN". */
		std::string Odds;
	};

	/** The rules' note, "3 181.2 196.2 12 7 5 flank even", read; false where it says nothing ("") or is not one. */
	bool Parse(const std::string& Note, Read& Out);
	/** ATTACK THE 102ND PANZER WITH YOUR 4TH ARMORED: the units by their short names, the enemy's as Recording::CallOf has it. */
	std::string Order(const std::string& Unit, const std::string& Target);
	/** One sentence, why. By is the short name of his other unit on that enemy. */
	std::string Reason(const Read& R, const std::string& By);
	/** The order as the rules take it (TC.landOrder). */
	std::string Command(const Read& R);

	/** The one offered now, and what he did about the last. */
	class Desk
	{
	public:
		/** The rules' newest word; an empty one takes the opening back. */
		void Take(const std::string& Note);
		/** The opening at the battle time shown: none before it was found (the rules are a little ahead of the picture), once
		 * its time is up, or once he has answered it. */
		const Read* Up(double Battle) const;
		/** How much of its time is left, 1 to 0. */
		double Left(double Battle) const;
		/** He has given the order: it is not offered again. */
		void Answer() { Answered = Last.N; }

	private:
		bool bHave = false;
		Read Last;
		int Answered = 0;
	};
}
