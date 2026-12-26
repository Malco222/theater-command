#pragma once

#include "Battle/SeaFeed.h"

#include <deque>
#include <string>

/**
 * The clock of a convoy's night as it is seen (release 2, the row "convoynight"; the owner, 26 December 2026: "Is there a
 * submarine battles and views of submarines underwater attacking as well as deaf charges? ... I want that added to the game").
 *
 * The rules run a night of ten hours in some twenty minutes: hours of open sea in seconds, and in real time what he would
 * watch (view.convoy.pace, src/battle/convoy/desk.ts). Nobody can look at ships that steam at six hundred times their pace,
 * and the show (Battle/SeaShow) cannot steam fifty of them through an hour in a second. So the picture does what a film does
 * with a night: a few seconds of the convoy as it is now, at the pace ships have, and a cut to how it is twenty minutes later;
 * while the plot he commands from runs on without a stop. When the rules come to something he would watch, the picture is
 * there just before it, and stays with it from then on, second for second, until it is over.
 *
 * It decides nothing of the night. Plain C++, no engine: Tools/sea_night plays whole nights through it.
 */
namespace SeaNight
{
	using Json = SeaFeed::Json;

	/** The night's own pace (view.convoy.pace.tempo): open sea; something near; torpedoes in the water; something to watch. */
	enum class Tempo : uint8_t { Quiet, Tense, Run, Scene };

	/** What each view tells of the night beside its ships (view.convoy). */
	struct Word
	{
		/** False: no convoy's night at all. */
		bool bIs = false;
		Tempo Goes = Tempo::Quiet;
		/** The middle of the convoy now (board metres, x east, y north), half its breadth and its length, and its way (metres a
		 * second, due north). */
		double X = 0.0, Y = 0.0, HalfW = 0.0, HalfL = 0.0, Speed = 0.0;
		/** Hours and minutes left of the dark, in the rules' own words ("Three hours and 47 minutes of dark left."). */
		std::string Dark;
		/** The rules are done with the night (dawn, or he gave it to his staff), though their count for the card may still be going
		 * on: no more of it comes. */
		bool bDone = false;
	};
	Word ReadWord(const Json& View);

	class Clock
	{
	public:
		/** The picture's seconds on one stretch of the empty hours before it cuts to the present. */
		static constexpr double Shot = 4.0;
		/** And no shot of them is shorter than this, whatever comes. */
		static constexpr double ShotLeast = 1.6;
		/** What he would watch is come to this long before it happens, and stayed with this long after the rules are done with it. */
		static constexpr double Before = 2.0, After = 3.0;
		/** Torpedoes nobody on his side knew of, which hit: the picture goes back to where they were fired, no further than this. */
		static constexpr double Launched = 120.0;
		/** The picture's pace between two things to watch, nothing leapt over: torpedoes running, a hunter turning in again. */
		static constexpr double Runs = 8.0;
		/** No leap for less than this, battle seconds: it goes there by steaming on. */
		static constexpr double LeapLeast = 20.0;
		/** Battle seconds asked of the rules at a time while the picture keeps step, and how far ahead of it they are kept. */
		static constexpr double Stride = 1.0, Ahead = 2.5;
		/** Real seconds between two questions in the empty hours. */
		static constexpr double Often = 0.1;

		void Begin(double T, const Word& First);
		/** A view of the rules has come: its moment, its word and its events. */
		void Told(double T, const Word& Is, const std::vector<SeaShow::Event>& Events);

		/** What to ask the rules before this frame is drawn: Seconds of the night at the picture's own step (bInStep), or so many
		 * real seconds at the night's own pace; 0: nothing. Asked again after each answer (Told), until it is 0. */
		struct Question { double Seconds = 0.0; bool bInStep = false; };
		/** RealSeconds: this frame's; Pace: his (0 held, 1, 2, 4). Once a frame, before Next. */
		void Frame(double RealSeconds, double HisPace);
		Question Next();

		/** The battle time to show now, once nothing is left to ask. Holds, above 0: the picture runs no faster than this and
		 * leaps nowhere (a view from under the water, a ship's end). bOver: the rules are done, and their last moment is gone to. */
		double Show(double Holds, bool bOver);
		/** The last Show is a cut: what lies between was not seen (SeaShow::Show::Leap). */
		bool Leapt() const { return bLeapt; }

		double Now() const { return T; }
		double Fed() const { return Last; }
		/** Battle seconds a real second the picture ran at in the last frame (a leap is no pace). */
		double Ran() const { return Pace; }
		/** The picture keeps step with the rules (something to watch is on, or near). */
		bool InStep() const { return bStep; }
		/** The latest word, and the convoy's middle as the picture shows it. */
		const Word& Latest() const { return Is; }
		void Middle(double At, double& X, double& Y) const;

	private:
		struct Look
		{
			double T = 0.0;
			Tempo Goes = Tempo::Quiet;
			/** The first moment to watch among its events (below 0 none), and whether a torpedo was fired in it. */
			double Watch = -1.0, Fired = -1.0;
			double X = 0.0, Y = 0.0;
		};
		/** Where the picture is to be for the first thing to watch ahead of it (below 0: there is none told yet). */
		double Due() const;
		/** The picture's pace where it stands: 1 by what he would watch, Runs between. */
		double PaceHere() const;

		std::deque<Look> Looks; // (from the last at or before the picture to the latest)
		Word Is;
		double T = 0.0, Last = 0.0, LastSlow = -1e18;
		double Real = 0.0, His = 1.0, Pace = 1.0, Since = 0.0, ShotFor = 0.0;
		bool bStep = false, bLeapt = false, bAsked = false;
	};
}
