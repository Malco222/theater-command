// Fighting on after the break (release 2, the row "pursue"): the game's own reader (Battle/LandFeed) on the battles
// pursue-deltas.ts wrote. Checked: the recording's phase goes none, asked, pursuing (none again where the battle ended at
// the break); who broke and who won; the break's second, never past what is fought; the latest end while a pursuit runs;
// and no phase at all with the row off.
// Usage: land_live_pursue_test <folder>
#include "Battle/LandFeed.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

namespace
{
	int Wrong = 0;
	void Check(bool bOk, const std::string& What)
	{
		if (!bOk)
		{
			++Wrong;
			std::printf("WRONG: %s\n", What.c_str());
		}
	}

	/** Reads a battle as the game grows it: the phases it went through, in their order ("0120"). */
	std::string Phases(const std::string& Folder, bool bQuick, LandFeed::Recording& Out)
	{
		std::ifstream Head(Folder + "/header.json");
		std::stringstream Whole;
		Whole << Head.rdbuf();
		std::string Error, Line;
		if (!LandFeed::ReadRecording(Whole.str(), Out, Error))
		{
			Check(false, Folder + ": the header: " + Error);
			return std::string();
		}
		std::string Seen = std::to_string(Out.After);
		std::ifstream In(Folder + "/deltas.jsonl");
		while (std::getline(In, Line))
		{
			if (Line.empty()) continue;
			LandFeed::Grown G;
			if (!LandFeed::AppendDelta(Line, Out, G, Error, bQuick))
			{
				Check(false, Folder + ": " + Error);
				return Seen;
			}
			if (Seen.back() != '0' + Out.After) Seen += std::to_string(Out.After);
			if (Out.After == 0) continue;
			Check(Out.AfterAt > 0.0 && Out.AfterAt <= Out.Fought + 1e-9, Folder + ": the break lies within what is fought");
			Check(Out.AfterBroke == 1 && Out.AfterWinner == 0, Folder + ": the defender broke, the attacker won");
			Check(Out.AfterBrokeName.size() > 5 && Out.AfterWinnerName.size() > 5 && Out.AfterBrokeName != Out.AfterWinnerName, Folder + ": both armies are named");
			// (asked, the clock comes right up to the break: nothing past it is fought)
			if (Out.After == 1) Check(Out.AfterAt == Out.Fought, Folder + ": asked, the battle stands at the break");
			if (Out.After == 2) Check(Out.AfterUntil > Out.AfterAt && Out.AfterUntil >= Out.Fought - 1.0, Folder + ": the pursuit's latest end is told");
		}
		Check(Out.bOver && Out.End >= Out.AfterAt, Folder + ": over, at the break or after it");
		return Seen;
	}
}

int main(int Argc, char** Argv)
{
	const std::string Root = Argc > 1 ? Argv[1] : ".";
	const struct { const char* Name; const char* Want; } Battles[] = { { "off", "0" }, { "end", "010" }, { "pursue", "012" }, { "pursued", "02" }, { "pursued-end", "02" } };
	for (const auto& B : Battles)
	{
		for (int Quick = 0; Quick < 2; ++Quick)
		{
			LandFeed::Recording R;
			const std::string Got = Phases(Root + "/" + B.Name, Quick != 0, R);
			Check(Got == B.Want, std::string(B.Name) + ": the phases " + Got + ", not " + B.Want);
			if (Quick == 0) std::printf("%s: phases %s, the break at %.2f s, over at %.2f s%s%s\n", B.Name, Got.c_str(), R.AfterAt, R.End, R.AfterBrokeName.empty() ? "" : ", broke: ", R.AfterBrokeName.c_str());
		}
	}
	std::printf(Wrong ? "FAIL: %d\n" : "PASS: a broken army pursued, as the game reads it\n", Wrong);
	return Wrong ? 1 : 0;
}
