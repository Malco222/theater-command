// When a battle's title card lifts (Battle/BattleOpening.h, tc.Speed.BattleCard), played over the frames of the 25 land
// battles the Mac opened in the night of 24 December 2026 (openings.txt, read out of its logs by openings.py), and over
// openings made up to try each of the rule's words.   card_test <openings.txt>
#include "Battle/BattleOpening.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Failed = 0;
	void Check(bool bTrue, const std::string& What)
	{
		if (!bTrue)
		{
			++Failed;
			std::printf("FAILED: %s\n", What.c_str());
		}
	}

	struct Frame
	{
		double Ms = 0.0, Game = 0.0, Draw = 0.0;
		double Whole() const { return std::fmax(Ms, std::fmax(Game, Draw)); }
	};

	std::vector<Frame> Read(std::istringstream& In)
	{
		std::vector<Frame> Out;
		std::string Word;
		while (In >> Word)
		{
			int Count = 0;
			Frame F;
			if (std::sscanf(Word.c_str(), "%dx%lf", &Count, &F.Ms) == 2)
			{
				F.Game = F.Ms * 0.5;
				F.Draw = F.Ms * 0.5;
				Out.insert(Out.end(), static_cast<size_t>(Count), F);
			}
			else if (std::sscanf(Word.c_str(), "%lf/%lf/%lf", &F.Ms, &F.Game, &F.Draw) == 3)
			{
				Out.push_back(F);
			}
		}
		return Out;
	}

	/** The shelf of tc.Speed.WarmField behind the card, by its own rule: a second at least, eight quick frames, eight seconds at most. */
	struct Shelf
	{
		int Quick = 0;
		bool bDone = false;
		void Step(double Ms, double Seconds)
		{
			Quick = Ms < 80.0 ? Quick + 1 : 0;
			bDone = bDone || Seconds >= 8.0 || (Seconds >= 1.0 && Quick >= 8);
		}
	};
	/** A stop: what an eye calls the picture standing still. */
	constexpr double Stop = 100.0;
}

int main(int Argc, char** Argv)
{
	using BattleOpening::Hold;
	using BattleOpening::Why;
	if (Argc < 2)
	{
		return 2;
	}
	std::ifstream File(Argv[1]);
	std::string Line;
	int Battles = 0, StopsBare = 0, StopsBehind = 0;
	double Longest = 0.0, Shortest = 99.0, Bare = 0.0, Behind = 0.0, Extra = 0.0;
	while (std::getline(File, Line))
	{
		std::istringstream In(Line);
		std::string Name;
		double Click = 0.0;
		int Piece = 0;
		In >> Name >> Click >> Piece;
		const std::vector<Frame> Frames = Read(In);
		Check(Piece > 0 && Frames.size() > 200, Name + ": read");
		for (const bool bShelf : { false, true })
		{
			Hold Card;
			Shelf Warm;
			double Clock = 0.0, Lifted = -1.0, LastStop = 0.0, Seen = 0.0;
			int Stops = 0, After = 0;
			Why Lift = Why::Held;
			for (size_t K = 0; K < Frames.size() && Clock < 10.0; ++K)
			{
				const Frame& F = Frames[K];
				Clock += F.Whole() / 1000.0;
				if (F.Whole() >= Stop)
				{
					++Stops;
					Seen += F.Whole() / 1000.0;
					LastStop = Lifted < 0.0 ? Clock : LastStop;
					After += Lifted >= 0.0 ? 1 : 0;
				}
				Warm.Step(F.Whole(), Clock);
				if (Lifted < 0.0)
				{
					Lift = Card.Step(F.Ms, F.Game, F.Draw, Clock, static_cast<int>(K) > Piece, bShelf && !Warm.bDone, false);
					Lifted = Lift == Why::Held ? -1.0 : Clock;
				}
			}
			Check(Lift == Why::Quick, Name + ": lifts because the frames are quick again");
			Check(Lifted > 0.0 && Lifted < 6.0, Name + ": within six seconds");
			Check(Lifted - LastStop < 1.0, Name + ": within a second of the last stop behind it");
			Check(After <= 1, Name + ": the picture runs from there");
			if (!bShelf)
			{
				std::printf("%-24s %4.1f s from the click to the field; %d stops after it, %.1f s in all; the card lifts %.1f s after the field, %.2f s after the last stop behind it, %d stops come later\n",
					Name.c_str(), Click, Stops, Seen, Lifted, Lifted - LastStop, After);
				++Battles;
				StopsBare += Stops;
				StopsBehind += After;
				Bare += Seen;
				Behind += Click + Lifted;
				Extra += Lifted - LastStop;
				Longest = std::fmax(Longest, Lifted);
				Shortest = std::fmin(Shortest, Lifted);
			}
			else
			{
				Check(Lifted >= 1.0, Name + ": the shelf's second is kept behind it");
			}
		}
	}
	Check(Battles == 25, "25 battles");
	const double N = Battles > 0 ? static_cast<double>(Battles) : 1.0;
	std::printf("%d battles: %d stops seen without the card (%.1f s a battle), %d with it; it stands %.1f to %.1f s over the laid field, %.2f s longer than the last stop on average, and %.1f s from the click on average\n",
		Battles, StopsBare, Bare / N, StopsBehind, Shortest, Longest, Extra / N, Behind / N);

	// The rule's words, one by one.
	{
		Hold Card; // (quick from the start: its least, not sooner; and not before the men are there)
		double Clock = 0.0;
		int K = 0;
		while (Card.Step(16.0, 8.0, 8.0, Clock += 0.016, K >= 100, false, false) == Why::Held && K < 5000) ++K;
		Check(K == 107, "eight quick frames counted from the first with the men there");
	}
	{
		Hold Card;
		double Clock = 0.0;
		int K = 0;
		while (Card.Step(16.0, 8.0, 8.0, Clock += 0.016, true, false, false) == Why::Held && K < 5000) ++K;
		Check(Clock >= BattleOpening::Least && Clock < BattleOpening::Least + 0.02, "its least");
	}
	for (int Which = 0; Which < 3; ++Which)
	{
		Hold Card; // (a frame slow on one count alone begins the row again)
		Why Lift = Why::Held;
		for (int K = 0; K < 7; ++K) Lift = Card.Step(16.0, 8.0, 8.0, 1.0, true, false, false);
		Check(Lift == Why::Held, "seven are not eight");
		Check(Card.Step(Which == 0 ? 90.0 : 16.0, Which == 1 ? 90.0 : 8.0, Which == 2 ? 90.0 : 8.0, 1.0, true, false, false) == Why::Held && Card.Quick == 0, "a slow frame on any count");
		Check(std::fabs(Card.Slowest - 90.0) < 1e-9 && Card.Frames == 8, "the slowest and the count for the log");
	}
	{
		Hold Card; // (never longer than its most, whatever happens)
		Check(Card.Step(900.0, 900.0, 5.0, BattleOpening::Most - 0.01, false, true, false) == Why::Held, "held to its most");
		Check(Card.Step(900.0, 900.0, 5.0, BattleOpening::Most, false, true, false) == Why::Longest, "and no longer");
	}
	{
		Hold Card; // (a battle that has something to say is not hidden)
		Check(Card.Step(900.0, 900.0, 5.0, 0.0, false, true, true) == Why::Asked, "lifted at once when the battle must be seen");
	}
	{
		Hold Card;
		Why Lift = Why::Held;
		for (int K = 0; K < 200; ++K) Lift = Card.Step(16.0, 8.0, 8.0, 1.0 + K * 0.016, true, true, false);
		Check(Lift == Why::Held, "held while something is got ready behind it");
		Check(Card.Step(16.0, 8.0, 8.0, 5.0, true, false, false) == Why::Quick, "and not a frame after");
	}
	double Last = 1.0;
	Check(std::fabs(BattleOpening::Left(0.0) - 1.0) < 1e-12 && std::fabs(BattleOpening::Left(-1.0) - 1.0) < 1e-12, "whole as it begins to clear");
	for (int K = 1; K <= 60; ++K)
	{
		const double Now = BattleOpening::Left(BattleOpening::Clears * K / 60.0);
		Check(Now < Last && Last - Now < 0.03, "clears evenly");
		Last = Now;
	}
	Check(std::fabs(Last) < 1e-12 && std::fabs(BattleOpening::Left(99.0)) < 1e-12, "gone");
	std::printf(Failed ? "%d checks failed\n" : "all checks pass\n", Failed);
	return Failed ? 1 : 0;
}
