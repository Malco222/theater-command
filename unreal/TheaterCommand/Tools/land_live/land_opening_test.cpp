// The opening his chief of staff points out (release 2, row `opening`), held without the engine: LandOpening reads the
// rules' note, says it in plain words, writes the order as the rules take it, and knows how long it stands. Run by
// Tools/land_live/opening.sh, which then plays battles on the game's own rules bundle and has this program ("say") read
// what the rules really tell: a line "<note>\t<unit>\t<target>\t<by>" in, "<order as json>\t<the sign's words>\t<why>" out.
#include "Battle/LandOpening.h"

#include <cmath>
#include <cstdio>
#include <iostream>
#include <set>

namespace
{
	int Checked = 0, Failed = 0;
	void Check(bool bHolds, const std::string& What)
	{
		++Checked;
		if (!bHolds)
		{
			++Failed;
			std::printf("FAIL %s\n", What.c_str());
		}
	}

	int Say()
	{
		std::string Line;
		while (std::getline(std::cin, Line))
		{
			std::string Part[4];
			size_t From = 0;
			for (std::string& P : Part)
			{
				const size_t To = Line.find('\t', From);
				P = Line.substr(From, To == std::string::npos ? std::string::npos : To - From);
				From = To == std::string::npos ? Line.size() : To + 1;
			}
			LandOpening::Read R;
			if (LandOpening::Parse(Part[0], R))
			{
				std::cout << LandOpening::Command(R) << '\t' << LandOpening::Order(Part[1], Part[2]) << '\t' << LandOpening::Reason(R, Part[3]) << std::endl;
			}
			else
			{
				std::cout << "not read" << std::endl;
			}
		}
		return 0;
	}
}

int main(int Argc, char** Argv)
{
	using namespace LandOpening;
	if (Argc > 1 && std::string(Argv[1]) == "say")
	{
		return Say();
	}
	// The note: every reason, and nothing taken of what is not one.
	Read R;
	Check(Parse("3 181.2 196.2 12 7 5 flank even", R) && R.N == 3 && R.From == 181.2 && R.Until == 196.2 && R.Unit == 12 && R.Target == 7 && R.By == 5 && R.Because == Why::Flank, "a note is read");
	Check(Parse("1 20.0 35.0 0 7 -1 near none", R) && R.By == -1 && R.Because == Why::Near && R.Unit == 0, "nobody on it yet");
	Check(Parse("1 20.0 35.0 2 7 -1 near", R), "a note with no word for the price is one");
	const Read Kept = R;
	for (const char* Bad : { "", "3", "3 181.2 196.2 12 7 5", "3 181.2 196.2 12 7 5 behind even", "0 181.2 196.2 12 7 5 flank even", "3 196.2 181.2 12 7 5 flank even", "3 181.2 196.2 -1 7 5 flank even", "3 181.2 196.2 12 -1 5 flank even", "x 181.2 196.2 12 7 5 flank even" })
	{
		Check(!Parse(Bad, R) && R.N == Kept.N && R.Unit == Kept.Unit && R.Because == Kept.Because, std::string("not a note, and nothing taken of it: ") + Bad);
	}
	// The words: numbered units with an article, others as they are called; each reason its own sentence, and a full one.
	Check(Order("4th Armored", "102nd Panzer") == "ATTACK THE 102ND PANZER WITH YOUR 4TH ARMORED", Order("4th Armored", "102nd Panzer"));
	Check(Order("Guards Tank", "1st Mortar") == "ATTACK THE 1ST MORTAR WITH YOUR GUARDS TANK", Order("Guards Tank", "1st Mortar"));
	Check(Order("1st Infantry Regiment", "Romanian 1st Infantry Regiment") == "ATTACK THE ROMANIAN 1ST INFANTRY REGIMENT WITH YOUR 1ST INFANTRY REGIMENT", "an enemy called the same");
	Check(Parse("3 181.2 196.2 12 7 5 flank even", R) && R.Odds == "ABOUT EVEN" && Parse("3 181.2 196.2 12 7 5 flank good", R) && R.Odds == "IN YOUR FAVOR" && Parse("1 20.0 35.0 2 7 -1 near", R) && R.Odds.empty(), "what the pointer says of it, in the pointer's words");
	std::set<std::string> Reasons;
	for (const char* Which : { "wavering", "flank", "held", "apart", "near" })
	{
		Check(Parse(std::string("1 20.0 35.0 2 7 5 ") + Which + " good", R), Which);
		const std::string Says = Reason(R, "3rd Armored");
		Reasons.insert(Says);
		Check(Says.size() > 20 && Says.size() < 80 && Says.back() == '.' && Says.front() >= 'A' && Says.front() <= 'Z', "one plain sentence: " + Says);
	}
	Check(Reasons.size() == 5, "five reasons, five sentences");
	Check(Parse("1 20.0 35.0 2 7 5 held good", R) && Reason(R, "3rd Armored") == "The 3rd Armored already has it busy." && Reason(R, "") == "Another of your units already has it busy.", "his other unit by its name, and without one");
	Check(Parse("1 20.0 35.0 2 7 5 flank good", R) && Reason(R, "3rd Armored") == "The 3rd Armored holds it in front, and its side is open to you.", "the side");
	Check(Command(R) == "{\"do\":\"attack\",\"units\":[2],\"target\":7}", Command(R));

	// The desk: up from the moment it was found, as his picture shows it, until its time is up, he answers it or the rules
	// take it back; an answered one never comes again, the next one does.
	Desk D;
	Check(!D.Up(0.0) && D.Left(0.0) == 0.0, "nothing before the first");
	D.Take("1 100.0 115.0 2 7 5 flank good");
	Check(!D.Up(99.9) && D.Up(100.0) && D.Up(115.0) && !D.Up(115.1), "up for its time");
	Check(D.Left(100.0) == 1.0 && std::abs(D.Left(107.5) - 0.5) < 1e-9 && D.Left(115.0) == 0.0 && D.Left(90.0) == 1.0 && D.Left(300.0) == 0.0, "the line along its foot runs out with it");
	D.Take("");
	Check(!D.Up(105.0), "taken back: gone at once");
	D.Take("1 100.0 115.0 2 7 5 flank good");
	Check(D.Up(105.0) != nullptr, "told again: it stands");
	D.Answer();
	Check(!D.Up(105.0), "answered: gone");
	D.Take("1 100.0 115.0 2 7 5 flank good");
	Check(!D.Up(105.0), "and never again");
	D.Take("2 130.0 145.0 3 7 -1 apart even");
	Check(D.Up(131.0) && D.Up(131.0)->N == 2 && D.Up(131.0)->Unit == 3, "the next one is up");
	D.Take("nonsense");
	Check(!D.Up(131.0), "a word that cannot be read takes it back, for the last one no longer holds");

	std::printf("%s: %d of %d hold\n", Failed ? "FAIL" : "The opening's words, order and time", Checked - Failed, Checked);
	return Failed ? 1 : 0;
}
