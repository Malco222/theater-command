// Tries Campaign/SaveKeeping.h on a pretend disk: one that fills up at every size, and a game that is stopped at every
// step of a save, for forty saves in a row. Ends with an error where a war is lost.
//   c++ -std=c++20 -I../../Source/TheaterCommand save_test.cpp -o /tmp/save_test && /tmp/save_test

#include "Campaign/SaveKeeping.h"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

namespace
{
	struct FStopped {};

	struct FDisk
	{
		std::map<std::string, std::string> Files;
		size_t Room = 1u << 30; // what the disk holds in all
		int StopAfter = -1; // the game stops at this step (each step is a half of a write or of a move)
		int Steps = 0;
		bool bNoMoves = false;

		void Step()
		{
			if (Steps++ == StopAfter)
			{
				throw FStopped();
			}
		}
		size_t Used() const
		{
			size_t Sum = 0;
			for (const auto& Each : Files) { Sum += Each.second.size(); }
			return Sum;
		}
		bool Write(const std::string& Name, const std::string& Text)
		{
			Files[Name].clear();
			Step(); // (opened, and empty)
			const size_t Free = Room > Used() ? Room - Used() : 0;
			Files[Name] = Text.substr(0, Text.size() / 2 < Free ? Text.size() / 2 : Free);
			Step(); // (half written)
			Files[Name] = Text.substr(0, Text.size() < Free ? Text.size() : Free);
			return Text.size() <= Free;
		}
		bool Move(const std::string& To, const std::string& From)
		{
			if (!Files.count(From) || (bNoMoves && To.find("save.json") == 0))
			{
				return false;
			}
			Step();
			Files.erase(To); // (the engine takes away what is there first, and then moves)
			Step();
			Files[To] = Files[From];
			Files.erase(From);
			return true;
		}
		void Remove(const std::string& Name) { Files.erase(Name); }
	};

	const SaveKeeping::TFiles<std::string> Names{"save.json", "save.json.writing", "save-before.json", "save-damaged.json"};

	std::string War(int Month) { return "{" + std::to_string(Month) + std::string(200, '.') + "}"; }
	bool Reads(const std::string& Text) { return Text.size() > 1 && Text.front() == '{' && Text.back() == '}'; }
	int MonthOf(const std::string& Text) { return std::atoi(Text.c_str() + 1); }

	/** What CONTINUE opens: the month of it, or -1. */
	int Opens(const FDisk& Disk)
	{
		for (int At = 0; At < SaveKeeping::Tries; ++At)
		{
			const auto Found = Disk.Files.find(SaveKeeping::Try(Names, At));
			if (Found != Disk.Files.end() && Reads(Found->second)) { return MonthOf(Found->second); }
		}
		return -1;
	}

	int Faults = 0;
	void Check(bool bFine, const char* What, int A = 0, int B = 0)
	{
		if (!bFine) { ++Faults; std::printf("FAULT: %s (%d, %d)\n", What, A, B); }
	}
}

int main()
{
	// Month by month: the save is this month's, and the one before is the month before's.
	FDisk Good;
	for (int Month = 1; Month <= 40; ++Month)
	{
		Check(SaveKeeping::Put(Good, Names, War(Month), true, false), "a month could not be saved", Month);
		Check(Opens(Good) == Month, "the save is not this month's", Month, Opens(Good));
		Check(Month == 1 || MonthOf(Good.Files["save-before.json"]) == Month - 1, "the one before is not the month before's", Month);
		Check(!Good.Files.count("save.json.writing"), "a file was left beside the save", Month);
		// (the menu opened in the same month: the month before stays the one before)
		Check(SaveKeeping::Put(Good, Names, War(Month), false, false), "the menu's save failed", Month);
		Check(Month == 1 || MonthOf(Good.Files["save-before.json"]) == Month - 1, "the menu's save took the month before's place", Month);
	}

	// A disk that fills up, at every size: the last save stands as it was, whole.
	for (size_t Room = Good.Used(); Room < Good.Used() + War(41).size() + 2; ++Room)
	{
		FDisk Full = Good;
		Full.Room = Room;
		const bool bWritten = SaveKeeping::Put(Full, Names, War(41), true, false);
		Check(Opens(Full) == (bWritten ? 41 : 40), "a full disk lost the war", static_cast<int>(Room), Opens(Full));
		Check(bWritten || (Full.Files["save.json"] == War(40) && Full.Files["save-before.json"] == War(39) && !Full.Files.count("save.json.writing")), "a full disk touched the last save", static_cast<int>(Room));
	}

	// The game stopped at every step of a save, with and without the month before kept: a war always opens, this one or the last.
	int Stops = 0;
	for (int Keep = 0; Keep < 2; ++Keep)
	{
		for (int At = 0;; ++At)
		{
			FDisk Cut = Good;
			Cut.StopAfter = At;
			Cut.Steps = 0;
			bool bStopped = false;
			try { SaveKeeping::Put(Cut, Names, War(41), Keep == 1, false); } catch (const FStopped&) { bStopped = true; }
			const int Found = Opens(Cut);
			Check(Found == 40 || Found == 41, "a stopped game lost the war", At, Found);
			if (!bStopped) { break; }
			++Stops;
			// (and the next start saves on from there)
			Cut.StopAfter = -1;
			Check(SaveKeeping::Put(Cut, Names, War(42), true, false) && Opens(Cut) == 42, "the next save after a stop failed", At, Opens(Cut));
		}
	}

	// A save that will not open is put aside, and never over the good one before it.
	FDisk Hurt = Good;
	Hurt.Files["save.json"] = War(40).substr(0, 90);
	Check(Opens(Hurt) == 39, "the one before does not open where the save is cut", Opens(Hurt));
	Check(SaveKeeping::Put(Hurt, Names, War(40), true, true) && Opens(Hurt) == 40, "no save after a damaged one");
	Check(Hurt.Files["save-before.json"] == War(39) && Hurt.Files["save-damaged.json"] == War(40).substr(0, 90), "a damaged save took the good one's place");

	// A disk that will not put the new one in its place: written where it belongs.
	FDisk Stuck = Good;
	Stuck.bNoMoves = true;
	Check(SaveKeeping::Put(Stuck, Names, War(41), false, false) && Opens(Stuck) == 41 && !Stuck.Files.count("save.json.writing"), "a save that cannot be moved is lost", Opens(Stuck));

	std::printf("40 months, %d stops, %d faults\n", Stops, Faults);
	return Faults == 0 ? 0 : 1;
}
