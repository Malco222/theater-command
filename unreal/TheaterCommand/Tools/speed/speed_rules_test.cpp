// Theater Command: an original WW2 strategy game. Personal, non-commercial.
//
// Tries the speed switches' rules that have nothing of Unreal's in them, on any computer: tc.Speed.Size's arithmetic
// against made-up graphics chips (Campaign/PictureSize.h), tc.Speed.Waste's rule (Campaign/WastedPictures.h) and
// tc.Speed.Tell's reading of what the Mac's own tools say (Campaign/SlowedMacWords.h), and the speed log's count of
// the engine's work on shaders (Campaign/ShaderSpell.h). From this folder:
//   c++ -std=c++20 -Wall -Wextra -Wshadow -Werror -I../../Source/TheaterCommand speed_rules_test.cpp -o /tmp/speed-rules && /tmp/speed-rules

#include "Campaign/PictureSize.h"
#include "Campaign/ShaderSpell.h"
#include "Campaign/SlowedMacWords.h"
#include "Campaign/WastedPictures.h"

#include <algorithm>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace
{
	int Failed = 0;

	void Check(bool bHolds, const char* What)
	{
		std::printf("%s  %s\n", bHolds ? "ok  " : "FAIL", What);
		Failed += bHolds ? 0 : 1;
	}

	struct FWalk
	{
		double Lowest = 1.0; // the smallest share drawn at
		double Last = 1.0;
		int Downs = 0, Ups = 0, Backs = 0;
		double Made = 0.0; // the frames a second over the last thirty seconds
		double Under = 0.0; // the share of the last half of the walk's seconds under 0.97 of what was asked, by two-second stretches
	};

	/** Walks a chip that takes ChipAt(second) ms at full size, half of it by the points drawn, for so many seconds. */
	FWalk Walk(double Seconds, double Cap, const std::function<double(double)>& ChipAt, double GameMs = 5.0, bool bAppleClock = true)
	{
		FPictureSize Size;
		FWalk Seen;
		double Now = 100.0;
		const double End = Now + Seconds;
		double LastFrames = 0.0, LastTime = 0.0;
		double StretchFrames = 0.0, StretchTime = 0.0, Under = 0.0, Judged = 0.0;
		unsigned Seed = 7;
		while (Now < End)
		{
			Seed = Seed * 1103515245u + 12345u;
			const double Noise = 1.0 + 0.04 * (static_cast<double>((Seed >> 16) & 1023u) / 1023.0 - 0.5);
			const double Full = ChipAt(Now - 100.0) * Noise;
			const double Chip = Full * (0.5 + 0.5 * Size.Share * Size.Share);
			double Took = std::max(Chip, GameMs);
			double Told = Chip;
			if (Cap > 0.0 && Took < 1000.0 / Cap)
			{
				Took = 1000.0 / Cap;
				Told = bAppleClock ? std::max(Chip, 0.93 * Took) : Chip; // (the chip slows its own clock to fill the time)
			}
			Now += Took * 0.001;
			switch (Size.Frame(Now, Took * 0.001, Told, Cap, true))
			{
			case FPictureSize::EStep::Down: ++Seen.Downs; break;
			case FPictureSize::EStep::Up: ++Seen.Ups; break;
			case FPictureSize::EStep::TakenBack: ++Seen.Backs; break;
			default: break;
			}
			Seen.Lowest = std::min(Seen.Lowest, Size.Share);
			if (End - Now < 30.0)
			{
				LastFrames += 1.0;
				LastTime += Took * 0.001;
			}
			if (Now - 100.0 > 0.5 * Seconds)
			{
				StretchFrames += 1.0;
				StretchTime += Took * 0.001;
				if (StretchTime >= 2.0)
				{
					Judged += 1.0;
					Under += StretchFrames / StretchTime < 0.97 * Size.Asked(Cap) ? 1.0 : 0.0;
					StretchFrames = StretchTime = 0.0;
				}
			}
		}
		Seen.Last = Size.Share;
		Seen.Made = LastTime > 0.0 ? LastFrames / LastTime : 0.0;
		Seen.Under = Judged > 0.0 ? Under / Judged : 0.0;
		std::printf("      size %.3f at the end (least %.3f), %d down, %d up, %d taken back, %.1f a second, %.0f in 100 of the later stretches short\n",
			Seen.Last, Seen.Lowest, Seen.Downs, Seen.Ups, Seen.Backs, Seen.Made, 100.0 * Seen.Under);
		return Seen;
	}
}

int main()
{
	{
		const FWalk W = Walk(300.0, 0.0, [](double) { return 15.0; });
		Check(W.Downs == 0 && W.Last == 1.0, "a cool chip with room is left alone");
	}
	{
		const FWalk W = Walk(300.0, 50.0, [](double) { return 15.0; });
		Check(W.Downs == 0 && W.Last == 1.0, "under a cap it keeps, a chip that slows its own clock is not taken for a busy one");
	}
	{
		const FWalk W = Walk(600.0, 0.0, [](double At) { return At < 120.0 ? 16.5 : 16.5 * 1.35; });
		Check(W.Last < 1.0 && W.Made >= 47.5, "a battle at 60 whose chip then runs 1.35 times as long is held near the aim");
		Check(W.Under < 0.10, "...and seldom short of it again");
	}
	{
		const FWalk W = Walk(600.0, 45.0, [](double At) { return At < 120.0 ? 17.0 : 17.0 * 1.42; });
		Check(W.Made >= 44.0 && W.Lowest >= 0.9, "under the hot pace's 45 a chip at 24 ms gives up under a tenth of the size");
	}
	{
		const FWalk W = Walk(600.0, 0.0, [](double) { return 40.0; });
		Check(W.Lowest >= 0.85 - 1e-9 && W.Last <= 0.851, "a chip far behind is given the least size and no less");
	}
	{
		const FWalk W = Walk(600.0, 0.0, [](double) { return 8.0; }, 26.0);
		Check(W.Downs == 0, "where the game's own thread is the reason, the picture is not made smaller for nothing");
	}
	{
		const FWalk W = Walk(900.0, 0.0, [](double At) { return At > 60.0 && At < 240.0 ? 24.0 : 15.5; });
		Check(W.Last == 1.0, "once the heavy minutes are over the picture comes back to its own size");
	}
	{
		const FWalk W = Walk(1200.0, 45.0, [](double At) { return At > 60.0 && At < 240.0 ? 26.0 : 15.5; });
		Check(W.Last == 1.0, "...under a cap too, where the room cannot be seen and is tried for");
	}
	{
		const FWalk W = Walk(1800.0, 50.0, [](double) { return 21.8; });
		Check(W.Ups + W.Backs + W.Downs <= 26, "a chip just short of the aim does not swing: few steps in half an hour");
		Check(W.Under < 0.05, "...and seldom runs short for them");
	}
	{
		// The chip's own times in four fights on the hot MacBook Air, 22 December 2026, five seconds apart, as the game stood
		// (Normandy twice, Prokhorovka twice). Before the wait after a fall these gave 25, 15, 14 and 11 changes of size.
		const std::vector<std::vector<double>> Fights = {
			{ 14.7, 14.2, 21.2, 18.5, 19.3, 21.8, 21.4, 18.4, 19.1, 18.1, 17.7, 16.7, 21.1, 18.7, 19.8, 20.8, 22.2, 22.0, 21.5, 22.6, 25.3, 23.4, 20.5, 24.8, 25.3, 24.6, 19.2, 19.1, 20.3, 20.1, 18.6, 18.5, 16.8, 20.2, 23.0, 21.3, 20.8, 22.3, 20.4, 21.4, 23.2, 22.1, 21.2, 22.6, 20.8, 20.1, 20.0, 20.8, 23.9, 22.2, 21.4 },
			{ 14.7, 14.2, 26.4, 22.6, 22.8, 25.6, 27.9, 27.3, 23.9, 22.4, 24.0, 23.2, 25.6, 23.4, 23.9, 24.3, 23.3, 21.1, 22.3, 23.0, 21.7, 24.5, 24.3, 24.5, 25.7, 27.0, 25.9, 25.2, 21.2, 21.8, 20.0, 19.8, 18.5, 22.5, 24.4, 24.3, 24.4, 24.2, 24.6, 22.8, 21.8, 19.2, 24.2, 26.4, 25.3, 24.5, 24.2, 23.8, 24.2, 24.0, 23.6 },
			{ 13.5, 16.1, 18.2, 20.8, 20.3, 25.8, 21.3, 30.3, 26.3, 23.5, 31.1, 26.4, 30.6, 29.9, 26.9, 18.9, 26.3, 23.8, 24.6, 29.6, 22.7, 21.5, 21.3, 21.0, 22.2, 19.2, 17.8, 16.9, 17.3, 19.2, 24.8, 27.9, 27.1, 26.1, 20.8, 20.0, 25.2, 24.0, 19.9, 22.5, 22.7 },
			{ 13.6, 12.9, 15.1, 16.2, 15.5, 20.1, 18.2, 23.0, 24.7, 21.7, 29.0, 26.1, 22.2, 32.1, 32.9, 36.0, 34.1, 31.2, 23.8, 25.8, 24.2, 22.0, 21.5, 22.0, 22.8, 21.8, 18.9, 19.5, 26.8, 20.0, 22.2, 29.6, 27.5, 31.0, 28.3, 22.9, 19.1, 22.8, 17.2, 19.7, 18.3 } };
		for (const std::vector<double>& Fight : Fights)
		{
			const double Long = 5.0 * static_cast<double>(Fight.size());
			const auto ChipAt = [&Fight](double At)
			{
				const std::size_t Which = static_cast<std::size_t>(At / 5.0);
				return Which < Fight.size() ? Fight[Which] : 15.5;
			};
			const FWalk W = Walk(Long, 0.0, ChipAt);
			Check(W.Ups + W.Backs + W.Downs <= 12, "a real fight on a hot Mac changes the size seldom");
			const FWalk After = Walk(Long + 240.0, 0.0, ChipAt);
			Check(After.Last == 1.0, "...and four minutes after it the picture is back at its own size");
		}
	}
	{
		FPictureSize Size;
		double Now = 10.0;
		for (int Index = 0; Index < 2000; ++Index)
		{
			Now += 0.1;
			Size.Frame(Now, 0.1, 5.0, 10.0, false);
		}
		Check(Size.Share == 1.0, "frames with the window behind say nothing");
	}
	{
		FWastedPictures Waste;
		Check(Waste.Cap(0.0, true, 0.0, false, false) == 62, "in front and in use: what the screen can show");
		Check(Waste.Cap(1.0, false, 1.0, false, false) == 62 && Waste.Cap(3.0, false, 3.0, false, false) == 62, "a glance at another window changes nothing");
		Check(Waste.Cap(3.6, false, 3.6, false, false) == 10 && Waste.Why == FWastedPictures::EWhy::Behind, "left behind another window: ten");
		Check(Waste.Cap(4.0, false, 4.0, false, true) == 30, "...thirty while a battle runs on it");
		Check(Waste.Cap(4.1, true, 0.0, false, false) == 62, "...and free the frame it comes forward");
		Check(Waste.Cap(20.0, true, 9.9, true, false) == 62 && Waste.Cap(20.2, true, 10.1, true, false) == 30, "the start screen left alone for ten seconds: thirty");
		Check(Waste.Cap(21.0, true, 0.0, true, false) == 62, "...and free at a touch");
		Check(Waste.Cap(50.0, true, 29.0, false, false) == 62 && Waste.Cap(52.0, true, 31.0, false, false) == 30, "the map left alone for thirty seconds: thirty");
		Check(Waste.Cap(90.0, true, 69.0, false, true) == 62, "a battle watched with no hand on it is never slowed");
	}
	{
		using namespace SlowedMacWords;
		const char* const Air = "System-wide power settings:\nCurrently in use:\n standby              1\n Sleep On Power Button 1\n hibernatefile        /var/vm/sleepimage\n powernap             0\n displaysleep         2\n tcpkeepalive         1\n lowpowermode         1\n womp                 0\n";
		const char* const AirOff = "Currently in use:\n powernap             1\n lowpowermode         0\n womp                 1\n";
		Check(SaysLowPower(Air), "Low Power Mode on is read");
		Check(!SaysLowPower(AirOff) && !SaysLowPower(""), "...off, and nothing said, are not");
		Check(SaysLowPower(" powermode            1") && !SaysLowPower(" powermode            2\n") && !SaysLowPower(" lowpowermode         10\n"), "...nor a high power mode");
		Check(SaysLowPower(u" lowpowermode         1\n"), "...in the letters Unreal keeps its text in on a Mac");

		const char* const Game = "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor /Users/player/Total War WW2/unreal/TheaterCommand/TheaterCommand.uproject -game -windowed -TheaterWorld -TheaterSpeedLog -abslog=/Users/player/Library/Logs/session.log";
		const std::string One = std::string("  812 ") + Game + "\n";
		const std::string Two = One + " 4100 " + Game + "\n";
		Check(OtherCopies(One.c_str(), 812) == 0, "his own copy is not another");
		Check(OtherCopies(Two.c_str(), 812) == 1 && OtherCopies(Two.c_str(), 4100) == 1, "a second copy is found from either");
		const std::string Older = One + " 4100 /Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor /Users/player/Total War WW2 B-17 test/unreal/TheaterCommand/TheaterCommand.uproject -game -windowed -TheaterWorld -TheaterSpeedLog -TheaterLandTrial=houses,church -TheaterLookCrisp\n";
		Check(OtherCopies(Older.c_str(), 812) == 1, "...an older copy of the game too, as on 15 December");
		const std::string Test = One + " 4100 " + Game + " -TheaterShots=/tmp/steps.txt\n";
		Check(OtherCopies(Test.c_str(), 812) == 0, "a test's run is not his to quit");
		const std::string Shell = One + "  900 /usr/bin/caffeinate -i " + Game + "\n  901 grep UnrealEditor TheaterCommand.uproject -game\n  902 /Applications/UnrealEditor.app/Contents/MacOS/UnrealEditor /x/TheaterCommand.uproject\n  903 /x/MacOS/UnrealEditor-Cmd /x/TheaterCommand.uproject -game\n";
		Check(OtherCopies(Shell.c_str(), 812) == 0, "a shell, the editor and the build's own program are not copies of the game");

		Check(!IsTestRun(Game) && !IsTestRun("") && !IsTestRun("../../x.uproject -game -TheaterWorld -TheaterSet=tc.Speed.Waste=2"), "the Play icon's own words are play");
		Check(IsTestRun("x.uproject -game -TheaterWorld -TheaterLandScene=normandy") && IsTestRun("-TheaterWorldwide") && IsTestRun("x -game -unattended") && IsTestRun("x \"-TheaterShots=/a b\""), "any other of the game's words, or -unattended, is a test");
	}
	{
		// The speed log's count of the engine's work on shaders (Campaign/ShaderSpell.h).
		using ESaid = FShaderSpell::ESaid;
		FShaderSpell Spell;
		bool bQuiet = true;
		for (int Frame = 0; Frame < 500; ++Frame)
		{
			bQuiet = bQuiet && Spell.Frame(0, 0.0167) == ESaid::Nothing;
		}
		Check(bQuiet && !Spell.bOpen && Spell.Spells == 0, "a battle in which nothing is compiled has no line");

		// (the Mac's first fallen tree of 24 December as it would read: nine jobs asked in three goes, two frames of 230
		// and 208 ms among them, three frames without a job between the goes, then nothing more)
		const int Jobs[] = { 2, 2, 0, 0, 0, 6, 6, 3, 1, 0, 0 };
		const double Took[] = { 0.0167, 0.230, 0.208, 0.0167, 0.0167, 0.0167, 0.215, 0.0167, 0.0167, 0.202, 0.0167 };
		bool bRight = Spell.Frame(Jobs[0], Took[0]) == ESaid::Began && Spell.Most == 2;
		for (int Frame = 1; Frame < 11; ++Frame)
		{
			bRight = bRight && Spell.Frame(Jobs[Frame], Took[Frame]) == ESaid::Nothing;
		}
		Check(bRight && Spell.bOpen, "a spell begins with its first job, said once, and goes on over a few frames without one");
		int Ended = 0, EndedAt = -1;
		for (int Frame = 2; Frame < 60; ++Frame) // (two quiet frames are behind it already)
		{
			if (Spell.Frame(0, 0.0167) == ESaid::Ended)
			{
				++Ended;
				EndedAt = Frame + 1;
			}
		}
		Check(Ended == 1 && EndedAt == FShaderSpell::QuietFrames && !Spell.bOpen && Spell.Spells == 1, "...and ends once, after thirty frames in a row without a job");
		Check(Spell.Most == 6 && Spell.Frames == 9 && Spell.Slow == 3, "its count: the most jobs in one frame, its frames with the bridged ones, those over 33 ms");
		Check(Spell.Seconds > 0.752 && Spell.Seconds < 0.754 && Spell.Worst > 229.9 && Spell.Worst < 230.1, "...its length to its last job and its longest frame");
		Check(Spell.Worst < 231.0 && Spell.Frames == 9, "the frames after its last job, a long one among them, are no part of it");

		// (a second spell begins clean)
		Check(Spell.Frame(4, 0.0167) == ESaid::Began && Spell.Most == 4 && Spell.Frames == 1 && Spell.Slow == 0, "the next spell counts from nothing");
		bool bBridged = true;
		for (int Frame = 0; Frame < FShaderSpell::QuietFrames - 1; ++Frame)
		{
			bBridged = bBridged && Spell.Frame(0, 0.050) == ESaid::Nothing;
		}
		Check(bBridged && Spell.Frame(1, 0.0167) == ESaid::Nothing && Spell.Frames == FShaderSpell::QuietFrames + 1 && Spell.Slow == FShaderSpell::QuietFrames - 1 && Spell.Worst > 49.9 && Spell.Worst < 50.1,
			"twenty-nine frames without a job are bridged by the job after them, and are the spell's");
	}
	std::printf(Failed ? "%d FAILED\n" : "all hold\n", Failed);
	return Failed ? 1 : 0;
}
