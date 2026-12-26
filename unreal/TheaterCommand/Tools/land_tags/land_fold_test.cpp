// One name for a corps whose units' names would crowd the general's screen (release 2, the row "corpsnames"): the checks
// of Battle/LandFold, the game's own code, no engine. Tools/land_tags/fold.sh builds and runs it.
#include "Battle/LandFold.h"

#include <cstdio>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace
{
	int Checked = 0, Failed = 0;

	void Check(bool bHolds, const char* What)
	{
		++Checked;
		if (!bHolds)
		{
			++Failed;
			std::printf("FAIL: %s\n", What);
		}
	}

	const LandFold::Box Field = { 8.0, 70.0, 1385.0, 800.0 };

	LandFold::Unit One(int Block, bool bMine, const char* Parent, double X, double Y, bool bTeam = false)
	{
		LandFold::Unit U;
		U.Block = Block;
		U.bMine = bMine;
		U.Parent = Parent;
		U.bTeam = bTeam;
		U.X = X;
		U.Y = Y;
		U.W = 120.0;
		U.H = 24.0;
		return U;
	}

	/** A side made big: thirteen more of his units, each a corps of its own, well apart on the field. */
	void Fill(std::vector<LandFold::Unit>& Units, bool bMine, int From = 500)
	{
		for (int K = 0; K < 13; ++K)
		{
			Units.push_back(One(From + K, bMine, ("Lone " + std::to_string(From + K)).c_str(), 100.0 + 95.0 * K, 700.0 + (K % 2) * 40.0));
		}
	}

	const LandFold::Corps* Named(const std::vector<LandFold::Corps>& All, const char* Parent, bool bMine = true)
	{
		for (const LandFold::Corps& C : All)
		{
			if (C.Parent == Parent && C.bMine == bMine)
			{
				return &C;
			}
		}
		return nullptr;
	}
}

int main()
{
	// 1. A small side keeps every name, though its units lie beyond one edge together.
	{
		LandFold::Book Book;
		std::vector<LandFold::Unit> Units;
		for (int K = 0; K < 12; ++K) Units.push_back(One(K, true, "IX Corps", -300.0, 100.0 + 30.0 * K));
		Check(Book.Fold(Units, Field).empty(), "twelve units keep their names");
		Units.push_back(One(12, true, "IX Corps", -300.0, 500.0));
		Check(Book.Fold(Units, Field).size() == 1 && Book.Last()[0].Blocks.size() == 13, "thirteen beyond one edge stand under one");
	}
	// 2. Beyond one edge: one plate, its place the middle of their names, its number at most -2 and the same next time.
	{
		LandFold::Book Book;
		std::vector<LandFold::Unit> Units;
		Fill(Units, true);
		for (int K = 0; K < 4; ++K) Units.push_back(One(K, true, "IX Corps", -400.0 - 50.0 * K, 200.0 + 100.0 * K));
		Units.push_back(One(9, true, "XVI Corps", 600.0, 300.0));
		Units.push_back(One(10, true, "XVI Corps", 900.0, 300.0));
		const std::vector<LandFold::Corps>& All = Book.Fold(Units, Field);
		Check(All.size() == 1, "one corps folds, the one beyond the edge");
		const LandFold::Corps* C = Named(All, "IX Corps");
		Check(C && C->Blocks == std::vector<int>({ 0, 1, 2, 3 }) && C->At == LandFold::Where::Left, "its four, beyond the left edge");
		Check(C && std::abs(C->X - (-475.0 + 60.0)) < 1e-6 && std::abs(C->Y - (350.0 + 12.0)) < 1e-6, "at the middle of their names");
		Check(C && C->Id <= -2 && !C->bTeams && !C->bChosen, "a number of its own, no teams' plate, not held");
		Check(Book.CorpsOf(2) == 0 && Book.CorpsOf(9) == -1 && Book.CorpsOf(500) == -1, "who stands under it");
		const int Id = C ? C->Id : 0;
		const std::vector<LandFold::Corps>& Again = Book.Fold(Units, Field);
		Check(Again.size() == 1 && Again[0].Id == Id, "the same number the next time");
	}
	// 3. On the field: apart, each its own name; touching, one; then apart only once well apart, and together again only
	// once touching.
	{
		LandFold::Book Book;
		std::vector<LandFold::Unit> Units;
		Fill(Units, true);
		Units.push_back(One(1, true, "XVI Corps", 400.0, 300.0));
		Units.push_back(One(2, true, "XVI Corps", 400.0 + 120.0 + 40.0, 300.0));
		Check(Book.Fold(Units, Field).empty(), "forty apart: two names");
		Units.back().X = 400.0 + 120.0 + 3.0;
		Check(Book.Fold(Units, Field).size() == 1 && Book.Last()[0].At == LandFold::Where::Field, "three apart: one");
		Units.back().X = 400.0 + 120.0 + 15.0;
		Check(Book.Fold(Units, Field).size() == 1, "fifteen apart, together before: still one");
		Units.back().X = 400.0 + 120.0 + 30.0;
		Check(Book.Fold(Units, Field).empty(), "thirty apart: two again");
		Units.back().X = 400.0 + 120.0 + 15.0;
		Check(Book.Fold(Units, Field).empty(), "fifteen apart, apart before: still two");
		// (one over the other counts as touching, and a third that touches one of two joins both)
		Units.back().X = 400.0;
		Units.back().Y = 300.0 + 24.0 + 2.0;
		Units.push_back(One(3, true, "XVI Corps", 400.0 + 120.0 + 2.0, 300.0 + 24.0 + 2.0));
		Check(Book.Fold(Units, Field).size() == 1 && Book.Last()[0].Blocks.size() == 3, "three in a knot");
		// (another corps' unit between them is nothing to them)
		Units.push_back(One(4, true, "XV Corps", 400.0, 300.0 - 26.0));
		Check(Book.Fold(Units, Field).size() == 1 && Book.CorpsOf(4) == -1, "a neighbour of another corps keeps its name");
	}
	// 4. One with something to say keeps its name; the rest stand under the corps'. A corps of two with one such: none.
	{
		LandFold::Book Book;
		std::vector<LandFold::Unit> Units;
		Fill(Units, true);
		for (int K = 0; K < 3; ++K) Units.push_back(One(K, true, "IX Corps", -400.0, 200.0 + 100.0 * K));
		Units[14].bOwn = true;
		const std::vector<LandFold::Corps>& All = Book.Fold(Units, Field);
		Check(All.size() == 1 && All[0].Blocks == std::vector<int>({ 0, 2 }) && Book.CorpsOf(1) == -1, "the shaken one stands out");
		Units[13].bOwn = true;
		Check(Book.Fold(Units, Field).empty(), "one left: its own name");
	}
	// 5. Held: all of them, the plate is held; some of them, those stand out under their own names.
	{
		LandFold::Book Book;
		std::vector<LandFold::Unit> Units;
		Fill(Units, true);
		for (int K = 0; K < 4; ++K) Units.push_back(One(K, true, "IX Corps", -400.0, 200.0 + 100.0 * K));
		for (int K = 13; K < 17; ++K) Units[static_cast<size_t>(K)].bChosen = true;
		Check(Book.Fold(Units, Field).size() == 1 && Book.Last()[0].bChosen && Book.Last()[0].Blocks.size() == 4, "all held: the plate held");
		Units[13].bChosen = Units[14].bChosen = false;
		Check(Book.Fold(Units, Field).size() == 1 && !Book.Last()[0].bChosen && Book.Last()[0].Blocks == std::vector<int>({ 0, 1 }), "two held: they stand out");
		Check(Book.CorpsOf(2) == -1 && Book.CorpsOf(3) == -1, "under their own names");
		Units[14].bChosen = true;
		Check(Book.Fold(Units, Field).empty(), "three of four held: the fourth alone keeps its name");
	}
	// 6. A unit under an edge's plate comes back onto the field only once its name is well inside.
	{
		LandFold::Book Book;
		std::vector<LandFold::Unit> Units;
		Fill(Units, true);
		for (int K = 0; K < 3; ++K) Units.push_back(One(K, true, "IX Corps", -400.0, 200.0 + 100.0 * K));
		Check(Book.Fold(Units, Field).size() == 1 && Book.Last()[0].Blocks.size() == 3, "three beyond the left edge");
		Units[13].X = Field.L + 10.0;
		Check(Book.Fold(Units, Field).size() == 1 && Book.Last()[0].Blocks.size() == 3, "ten inside: still under the plate");
		Units[13].X = Field.L + 30.0;
		Check(Book.Fold(Units, Field).size() == 1 && Book.Last()[0].Blocks.size() == 2 && Book.CorpsOf(0) == -1, "thirty inside: its own name");
		Units[13].X = Field.L + 10.0;
		Check(Book.CorpsOf(0) == -1 && Book.Fold(Units, Field).size() == 1 && Book.CorpsOf(0) == -1, "ten inside, on the field before: still its own");
		Units[13].X = Field.L - 2.0;
		Check(Book.Fold(Units, Field).size() == 1 && Book.CorpsOf(0) == 0, "over the edge: under the plate again");
	}
	// 7. Beyond two edges: two plates when they are far from each other, one when they are round the corner.
	{
		LandFold::Book Book;
		std::vector<LandFold::Unit> Units;
		Fill(Units, true);
		Units.push_back(One(0, true, "IX Corps", -400.0, 500.0));
		Units.push_back(One(1, true, "IX Corps", -400.0, 600.0));
		Units.push_back(One(2, true, "IX Corps", 700.0, -200.0));
		Units.push_back(One(3, true, "IX Corps", 900.0, -200.0));
		Check(Book.Fold(Units, Field).size() == 2 && Book.Last()[0].Id != Book.Last()[1].Id, "left and top, far apart: two plates, two numbers");
		Check(Book.Last()[0].At == LandFold::Where::Left && Book.Last()[1].At == LandFold::Where::Top, "which edge each");
		Units[15].X = 60.0;
		Units[13].Y = 120.0;
		// (the second of the left edge goes down it, further than those under one plate stay together)
		Units[14].Y = 700.0;
		Check(Book.Fold(Units, Field).size() == 1 && Book.Last()[0].Blocks == std::vector<int>({ 0, 2 }) && Book.CorpsOf(1) == -1 && Book.CorpsOf(3) == -1, "round the corner from each other: one plate, the far ones by themselves");
		Units[14].Y = 350.0;
		Units[16].X = 300.0;
		Check(Book.Fold(Units, Field).size() == 1 && Book.Last()[0].Blocks.size() == 4, "the others near them along the edges: all four under it");
	}
	// 7b. Beyond one edge but far from each other along it (the enemy's tanks on either flank): a plate each way.
	{
		LandFold::Book Book;
		std::vector<LandFold::Unit> Units;
		Fill(Units, true);
		for (int K = 0; K < 3; ++K) Units.push_back(One(K, true, "Tank Army", 20.0 + 130.0 * K, -300.0));
		for (int K = 3; K < 6; ++K) Units.push_back(One(K, true, "Tank Army", 700.0 + 130.0 * K, -300.0));
		const std::vector<LandFold::Corps>& All = Book.Fold(Units, Field);
		Check(All.size() == 2 && All[0].Blocks == std::vector<int>({ 0, 1, 2 }) && All[1].Blocks == std::vector<int>({ 3, 4, 5 }), "three on each flank beyond the top: two plates");
		Check(All.size() == 2 && All[0].At == LandFold::Where::Top && All[1].At == LandFold::Where::Top && All[0].Id != All[1].Id, "both at the top, a number each");
		const int LeftId = All.empty() ? 0 : All[0].Id;
		// (the right three come along the edge toward the left three: 13 + 2 is the last of the left, 13 + 3 the first of the right)
		auto Shift = [&Units](double FirstX) { for (int K = 3; K < 6; ++K) Units[static_cast<size_t>(13 + K)].X = FirstX + 130.0 * (K - 3); };
		Shift(280.0 + 480.0);
		Check(Book.Fold(Units, Field).size() == 2, "480 along, apart before: still two");
		Shift(280.0 + 430.0);
		Check(Book.Fold(Units, Field).size() == 1 && Book.Last()[0].Blocks.size() == 6 && Book.Last()[0].Id == LeftId, "430 along: one plate, the first's number");
		Shift(280.0 + 500.0);
		Check(Book.Fold(Units, Field).size() == 1, "500 along, together before: still one");
		Shift(280.0 + 560.0);
		Check(Book.Fold(Units, Field).size() == 2 && Book.Last()[0].Id == LeftId && Book.Last()[1].Id != LeftId, "560 along: two again, the first keeps its number");
		// (a chain: each within reach of the next)
		for (int K = 0; K < 6; ++K) Units[static_cast<size_t>(13 + K)].X = 20.0 + 400.0 * K;
		Check(Book.Fold(Units, Field).size() == 1 && Book.Last()[0].Blocks.size() == 6, "400 from one to the next all along: one plate");
	}
	// 8. Gun teams alone under a plate are said to be teams; with a division they are not.
	{
		LandFold::Book Book;
		std::vector<LandFold::Unit> Units;
		Fill(Units, true);
		Units.push_back(One(0, true, "IX Corps", 300.0, 900.0, true));
		Units.push_back(One(1, true, "IX Corps", 500.0, 900.0, true));
		Check(Book.Fold(Units, Field).size() == 1 && Book.Last()[0].bTeams && Book.Last()[0].At == LandFold::Where::Bottom, "two teams beyond the foot");
		Units.push_back(One(2, true, "IX Corps", 700.0, 900.0));
		Check(Book.Fold(Units, Field).size() == 1 && !Book.Last()[0].bTeams, "with a division: the corps");
	}
	// 8b. Once their army has broken, those that run go under a plate of their own, apart from the rest of their corps.
	{
		LandFold::Book Book;
		std::vector<LandFold::Unit> Units;
		Fill(Units, true);
		for (int K = 0; K < 5; ++K) Units.push_back(One(K, true, "XIV Corps", -400.0, 200.0 + 60.0 * K));
		Check(Book.Fold(Units, Field).size() == 1, "steady: one plate");
		const int Steady = Book.Last()[0].Id;
		for (size_t K = Units.size() - 3; K < Units.size(); ++K) Units[K].bRuns = true;
		const std::vector<LandFold::Corps>& Now = Book.Fold(Units, Field);
		Check(Now.size() == 2 && Now[0].Parent == "XIV Corps" && Now[1].Parent == "XIV Corps", "two plates of one corps");
		Check(Now.size() == 2 && !Now[0].bRuns && Now[0].Blocks == std::vector<int>({ 0, 1 }) && Now[0].Id == Steady, "those that stand keep the plate they had");
		Check(Now.size() == 2 && Now[1].bRuns && Now[1].Blocks == std::vector<int>({ 2, 3, 4 }) && Now[1].Id != Steady, "those that run have their own");
	}
	// 9. Each side by itself, his own first; a unit of no formation keeps its name.
	{
		LandFold::Book Book;
		std::vector<LandFold::Unit> Units;
		for (int K = 0; K < 5; ++K) Units.push_back(One(100 + K, false, "9th Army", 300.0 + 150.0 * K, -100.0));
		Fill(Units, false, 600);
		for (int K = 0; K < 3; ++K) Units.push_back(One(K, true, "IX Corps", -400.0, 200.0 + 100.0 * K));
		Check(Book.Fold(Units, Field).size() == 1 && !Book.Last()[0].bMine, "his three are few: only the enemy's fold");
		Fill(Units, true);
		Units.push_back(One(50, true, "", -400.0, 300.0));
		Units.push_back(One(51, true, "", -400.0, 330.0));
		const std::vector<LandFold::Corps>& All = Book.Fold(Units, Field);
		Check(All.size() == 2 && All[0].bMine && All[0].Parent == "IX Corps" && !All[1].bMine && All[1].Parent == "9th Army", "his own first");
		Check(Book.CorpsOf(50) == -1 && Book.CorpsOf(51) == -1, "of no formation: their own names");
		// (the same corps' name on both sides is two corps)
		Units.push_back(One(60, false, "IX Corps", -400.0, 400.0));
		Units.push_back(One(61, false, "IX Corps", -400.0, 430.0));
		Check(Book.Fold(Units, Field).size() == 3 && Named(Book.Last(), "IX Corps", false) && Named(Book.Last(), "IX Corps", false)->Blocks.size() == 2, "a name both sides bear");
		Check(Named(Book.Last(), "IX Corps", true)->Id != Named(Book.Last(), "IX Corps", false)->Id, "two numbers");
	}
	// 10. A view flown over an army of ten corps: at every step each unit under one name only, no plate of one unit, none
	// with something to say under a plate, every number its own; and over the whole flight a name changes hands rarely.
	{
		LandFold::Book Book;
		std::mt19937 Dice(1942);
		std::uniform_real_distribution<double> Spread(-1.0, 1.0);
		std::vector<LandFold::Unit> Home;
		for (int Corps = 0; Corps < 10; ++Corps)
		{
			for (int K = 0; K < 6; ++K)
			{
				LandFold::Unit U = One(Corps * 10 + K, Corps < 7, ("Corps " + std::to_string(Corps)).c_str(), 400.0 * (Corps % 5) + 130.0 * (K % 3) + 20.0 * Spread(Dice), (Corps < 7 ? 500.0 : -300.0) + 300.0 * (Corps / 5) + 60.0 * (K / 3) + 10.0 * Spread(Dice), K >= 4);
				U.bOwn = (Corps * 10 + K) % 17 == 0;
				Home.push_back(U);
			}
		}
		bool bOnce = true, bNoLone = true, bNoOwn = true, bNumbers = true;
		int Changes = 0, Steps = 0;
		std::vector<int> Before(100, -9);
		for (double Pan = -1500.0; Pan <= 1500.0; Pan += 3.0, ++Steps)
		{
			std::vector<LandFold::Unit> Units = Home;
			for (LandFold::Unit& U : Units)
			{
				U.X -= Pan;
				U.Y += 0.4 * Pan;
			}
			const std::vector<LandFold::Corps>& All = Book.Fold(Units, Field);
			std::set<int> Seen, Numbers;
			for (size_t C = 0; C < All.size(); ++C)
			{
				bNoLone = bNoLone && All[C].Blocks.size() >= 2;
				bNumbers = bNumbers && All[C].Id <= -2 && Numbers.insert(All[C].Id).second;
				for (const int Block : All[C].Blocks)
				{
					bOnce = bOnce && Seen.insert(Block).second && Book.CorpsOf(Block) == static_cast<int>(C);
					bNoOwn = bNoOwn && Block % 17 != 0;
				}
			}
			for (const LandFold::Unit& U : Units)
			{
				const int Now = Book.CorpsOf(U.Block) < 0 ? -1 : All[static_cast<size_t>(Book.CorpsOf(U.Block))].Id;
				Changes += Before[static_cast<size_t>(U.Block)] != -9 && Before[static_cast<size_t>(U.Block)] != Now ? 1 : 0;
				Before[static_cast<size_t>(U.Block)] = Now;
			}
		}
		Check(bOnce, "the flight: each unit under one name only");
		Check(bNoLone, "the flight: no plate for one unit");
		Check(bNoOwn, "the flight: none with something to say under a plate");
		Check(bNumbers, "the flight: every plate a number of its own");
		// (sixty units, a thousand steps: each crosses an edge or two and meets a neighbour or two, no more)
		std::printf("the flight: %d steps, %d changes of name among 60 units\n", Steps, Changes);
		Check(Changes < 60 * 8, "the flight: names change hands rarely");
	}
	// 11. The corps' name as its plate has it.
	{
		Check(LandFold::Brief("Seventh Army: LXXXIV Corps (352nd and 716th Divisions)") == "LXXXIV Corps", "the army and the brackets off");
		Check(LandFold::Brief("II Corps (1st Infantry and 1st Armored Divisions)") == "II Corps", "the brackets off");
		Check(LandFold::Brief("First Army: VIII Corps (8th, 79th and 83rd Infantry, 4th Armored)") == "VIII Corps", "a long one");
		Check(LandFold::Brief("Tobruk garrison (9th Australian Division)") == "Tobruk garrison", "a garrison");
		Check(LandFold::Brief("Kharkov Military District") == "Kharkov Military District" && LandFold::Brief("XVI Corps") == "XVI Corps", "plain names as they are");
		Check(LandFold::Brief("") == "" && LandFold::Brief("(a)") == "(a)" && LandFold::Brief("Army: ") == "Army: ", "nothing left: the name as it is");
	}
	std::printf("%s: %d checked, %d failed\n", Failed == 0 ? "all passed" : "FAILED", Checked, Failed);
	return Failed == 0 ? 0 : 1;
}
