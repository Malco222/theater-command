#pragma once

// A live sea battle played by itself, for the Mac's check (release 2, the row "seacommand"; Battle/SEA-LIVE.md): a short
// text of what he would press and when, read, kept in time and done at the desk here; ASeaBattle runs it (SeaBattleLive.cpp)
// and takes its pictures. Plain C++: Tools/sea_live plays the same texts in the cloud first.

#include "Battle/ConvoyDesk.h"
#include "Battle/SeaAdmiral.h"
#include "Battle/SeaFreeEyeGlue.h"
#include "Battle/SeaShow.h"

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace SeaLive
{
	/**
	 * One step: when, and what. A line of the text: "<when> <verb> <words...>"; "#" begins a comment.
	 *   when   4        four real seconds after the battle opened
	 *          +2       two real seconds after the step before it (the battle's clock stands while he holds it or is asked)
	 *          @600     when the battle's own clock reads 600 s
	 *          shot:into-a-sea+2   two real seconds into the film camera's next shot of that name (SeaDirector::NameOf, "-" for a
	 *                   blank), whenever it comes. Steps that still wait for one once the battle is over are passed by.
	 *          over+3   three real seconds after the battle is over
	 *   verb   press <button>            the desk's button by its name (SeaAdmiral.h, Press)
	 *          key <name>                a key of the desk's, pressed and let go ("Space", "Enter", "F", "1")
	 *          down <name>, up <name>    a camera key held and let go (W A S D Q E)
	 *          pick mine|enemy <n>       a click on the nth ship's tag of that side, the first 0
	 *          order mine|enemy <n>      a right click on it
	 *          order sea <across> <down> a right click at a share of the window (0 to 1)
	 *          wheel <notches>, slide <right> <ahead>, twist <degrees>
	 *          picture <name>            a picture with the screen in it
	 *          quit                      the game ends
	 */
	struct DriveStep
	{
		enum class When { Real, After, Battle, Shot, Over };
		When Clock = When::Real;
		double At = 0.0;
		/** (When::Shot: the shot's name, as the director says it) */
		std::string Shot;
		std::string Verb;
		std::vector<std::string> Words;

		double Number(size_t Word) const { return Word < Words.size() ? std::strtod(Words[Word].c_str(), nullptr) : 0.0; }
	};

	/** The steps in their order: each waits for the one before it. */
	struct Drive
	{
		std::vector<DriveStep> Steps;
		size_t Next = 0;
		/** (when the last step was done, real seconds) */
		double DoneAt = 0.0;
		/** The shot the last step of that kind was done in: when its cut came (real seconds), and how far into it. */
		double CutAt = -1.0e9, IntoCut = 0.0;

		bool On() const { return Next < Steps.size(); }
		/** The next step if its time has come (Over: real seconds since the battle was over, below 0 while it is not), taken off
		 * the list; else null. Shot, Into: the film camera's shot and the real seconds since its cut; null, there is none. */
		const DriveStep* Due(double Real, double Battle, double Over, const char* Shot = nullptr, double Into = 0.0)
		{
			while (Over >= 0.0 && On() && Steps[Next].Clock == DriveStep::When::Shot) ++Next;
			if (!On()) return nullptr;
			const DriveStep& Step = Steps[Next];
			if (Step.Clock == DriveStep::When::Shot)
			{
				// (two steps in one shot as long as the second is the later one; else it waits for the next of that name)
				const bool bSame = std::abs(Real - Into - CutAt) < 1.0;
				if (!Shot || Step.Shot != Shot || Into < Step.At || Into > Step.At + 1.0 || (bSame && Step.At <= IntoCut)) return nullptr;
				CutAt = Real - Into;
				IntoCut = Step.At;
				++Next;
				DoneAt = Real;
				return &Step;
			}
			const double Now = Step.Clock == DriveStep::When::Real ? Real : Step.Clock == DriveStep::When::After ? Real - DoneAt : Step.Clock == DriveStep::When::Battle ? Battle : Over;
			if (Now < Step.At) return nullptr;
			++Next;
			DoneAt = Real;
			return &Step;
		}
	};

	/** The text read; false, with why and the line, where one does not read. */
	bool ReadDrive(const std::string& Text, Drive& Out, std::string& OutWhy);

	/** What a drive's hand has under it: the picture as shown (GlassOf's), the leading ships in it and whose each is (0 the
	 * attacker's, 1 the defender's), his side, and the window's size in the screen's own units. */
	struct Bench
	{
		SeaAdmiral::Desk* Desk = nullptr;
		/** A convoy's night: the desk he commands it from has the buttons, its keys and the clicks (null: a battle of fleets). */
		ConvoyDesk::Desk* Night = nullptr;
		SeaFreeEye::Hands* Hands = nullptr;
		const std::vector<SeaAdmiral::Stand>* Stands = nullptr;
		const std::vector<int>* Sides = nullptr;
		int MySide = 0;
		SeaAdmiral::Lens Glass;
		double Wide = 0.0, High = 0.0;
	};
	/** Whose each of Stands is, for the Bench. */
	void SidesOf(const SeaShow::Show& Show, const std::vector<SeaAdmiral::Stand>& Stands, std::vector<int>& Out);

	/** One step done at his desk and on his camera. False: nothing took it (no such button now, no such ship in the picture).
	 * "picture" and "quit" are the scene's to do: nothing is done here, and true. */
	bool Do(const DriveStep& Step, const Bench& At);
}
