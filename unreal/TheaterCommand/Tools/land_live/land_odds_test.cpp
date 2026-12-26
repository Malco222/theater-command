// The words by his pointer for what an attack would cost (release 2, row `odds`), held without the engine: LandOdds
// reads the rules' note, says it in plain words, and asks no oftener than it should. Run by Tools/land_live/odds.sh.
#include "Battle/LandOdds.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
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
}

int main()
{
	using namespace LandOdds;
	// The note: the four words, and nothing taken of what is not one.
	Read R;
	Check(Parse("costly 1.8 3 1", R) && R.Says == Word::Costly && R.Price == 1.8 && R.Near == 3 && R.Ahead == 1, "a note is read");
	Check(Parse("good 0.6 0 0", R) && R.Says == Word::Good && Parse("even 1.0 1 0", R) && R.Says == Word::Even && Parse("dear 2.9 5 0", R) && R.Says == Word::Dear, "each word");
	const Read Kept = R;
	for (const char* Bad : { "", "costly", "costly 1.8", "costly 1.8 3", "cheap 1.8 3 0", "costly 0 3 0", "costly 1.8 -1 0", "costly 1.8 3 -1", "costly x 3 0" })
	{
		Check(!Parse(Bad, R) && R.Says == Kept.Says && R.Price == Kept.Price && R.Near == Kept.Near, std::string("not a note, and nothing taken of it: ") + Bad);
	}
	// The words: each its own, and the price it names is the price the rules named.
	std::set<std::string> Heads;
	for (const Word W : { Word::Good, Word::Even, Word::Costly, Word::Dear }) Heads.insert(Head({ W, 1.0, 0, 0 }));
	Check(Heads.size() == 4, "four heads");
	Check(Trade({ Word::Costly, 1.3, 2, 0 }) == "You would lose about three for every two of theirs.", "1.3: three for two");
	Check(Trade({ Word::Costly, 1.4, 2, 0 }) == "You would lose about two for each one of theirs." && Trade({ Word::Costly, 2.1, 2, 0 }) == Trade({ Word::Costly, 1.4, 2, 0 }), "1.4 to 2.1: two for one");
	Check(Trade({ Word::Dear, 2.1, 2, 0 }) == "You would lose more than two for each one of theirs.", "a bad trade from 2.1: more than two");
	Check(Trade({ Word::Dear, 2.7, 2, 0 }) == "You would lose about three for each one of theirs.", "2.7: about three");
	Check(Others({ Word::Even, 1.0, 1, 0 }) == "1 other enemy unit can fire on you there." && Others({ Word::Even, 1.0, 4, 0 }) == "4 other enemy units can fire on you there.", "one, and more");
	Check(Others({ Word::Even, 1.0, 0, 0 }) == "No other enemy you have met can fire on you there.", "none that he knows of");
	Check(Others({ Word::Dear, 3.0, 5, 2 }) == "2 enemy units stand in your way. 5 can fire on you there." && Others({ Word::Even, 1.0, 0, 1 }) == "1 enemy unit stands in your way.", "those in the way first");

	// The desk: a new pointing is asked at once, the same one once a second, and an old answer is never said of a new enemy.
	Desk D;
	std::string Q;
	Check(!D.Ask({}, 7, 0.0, Q) && !D.Ask({ 1 }, -1, 0.1, Q) && !D.Now(), "nobody in hand, or nobody pointed at: nothing asked");
	Check(D.Ask({ 1, 2 }, 7, 1.0, Q) && Q == "[[1,2],7]", "asked: " + Q);
	Check(!D.Now(), "nothing said before the answer");
	int Asks = 0;
	for (int K = 1; K <= 300; ++K)
	{
		std::string Same;
		Asks += D.Ask({ 1, 2 }, 7, 1.0 + K / 60.0, Same) ? 1 : 0;
	}
	Check(Asks >= 4 && Asks <= 5, "five seconds on the same enemy ask five times at most: " + std::to_string(Asks));
	D.Take(Q, "costly 1.8 3 0");
	Check(D.Now() && D.Now()->Says == Word::Costly, "the answer is said");
	std::string Next;
	Check(D.Ask({ 1, 2 }, 8, 6.05, Next) && Next == "[[1,2],8]" && !D.Now(), "another enemy: asked at once, the old answer gone");
	D.Take(Q, "good 0.6 0 0");
	Check(!D.Now(), "a late answer about the last one is let go");
	D.Take(Next, "");
	Check(!D.Now(), "the rules say nothing: nor does the pointer");
	D.Take(Next, "even 1.1 2 0");
	Check(D.Now() && D.Now()->Says == Word::Even, "and then they do");
	Check(!D.Ask({ 1, 2 }, -1, 6.2, Next) && !D.Now(), "he points elsewhere: nothing said");

	// Where its plate stands: never under the pointer, never outside, and clear of the reports wherever there is room.
	const Box Room = { 8.0, 72.0, 1385.0, 760.0 };
	const std::vector<Box> News = { { 18.0, 70.0, 394.0, 89.0 }, { 18.0, 90.0, 242.0, 109.0 }, { 18.0, 110.0, 258.0, 129.0 }, { 560.0, 72.0, 830.0, 100.0 } };
	const auto Meets = [](const Box& A, const Box& B) { return A.Left < B.Right && B.Left < A.Right && A.Top < B.Bottom && B.Top < A.Bottom; };
	const Box Usual = Place(700.0, 330.0, 400.0, 70.0, Room, News);
	Check(Usual.Left == 716.0 && Usual.Top == 346.0 && Usual.Right == 1116.0 && Usual.Bottom == 416.0, "in the open: under the pointer to the right");
	int Under = 0, Outside = 0, Over = 0, FarOff = 0;
	for (double X = 0.0; X <= 1393.0; X += 7.0)
	{
		for (double Y = 67.0; Y <= 765.0; Y += 7.0)
		{
			const Box B = Place(X, Y, 400.0, 70.0, Room, News);
			Under += X > B.Left && X < B.Right && Y > B.Top && Y < B.Bottom;
			Outside += B.Left < Room.Left || B.Top < Room.Top || B.Right > Room.Right || B.Bottom > Room.Bottom;
			for (const Box& T : News) Over += Meets(B, T);
			const double Dx = std::max({ B.Left - X, X - B.Right, 0.0 }), Dy = std::max({ B.Top - Y, Y - B.Bottom, 0.0 });
			FarOff += std::hypot(Dx, Dy) > 80.0;
		}
	}
	Check(Under == 0 && Outside == 0 && Over == 0 && FarOff == 0, "every place of the pointer: " + std::to_string(Under) + " under it, " + std::to_string(Outside) + " outside, "
		+ std::to_string(Over) + " over a report, " + std::to_string(FarOff) + " far off");
	const Box Full = Place(200.0, 100.0, 180.0, 50.0, { 0.0, 0.0, 300.0, 200.0 }, { { 0.0, 0.0, 300.0, 200.0 } });
	Check(Full.Left >= 0.0 && Full.Right <= 300.0 && Full.Top >= 0.0 && Full.Bottom <= 200.0, "no place free: inside all the same");
	// The attacks he sent in, for the after card (row `nexttime`): each once, with what stood by his pointer the first time.
	Ledger Book;
	const Read Costly = { Word::Costly, 1.8, 2, 0 }, Good = { Word::Good, 0.6, 0, 0 }, Dear = { Word::Dear, 3.0, 4, 1 };
	Check(Book.Sent() == 0 && Book.Bad() == 0, "nothing sent, nothing told");
	Book.Took({ 1, 2 }, 7, &Costly);
	Book.Took({ 2, 1 }, 7, &Good);
	Check(Book.Sent() == 1 && Book.Bad() == 1, "the same units at the same enemy again are one attack, and the first word stands");
	Book.Took({ 1 }, 7, &Good);
	Book.Took({ 1, 2 }, 8, &Dear);
	Check(Book.Sent() == 3 && Book.Bad() == 2, "other units, or another enemy, are another");
	Book.Took({ 3 }, 9, nullptr);
	Check(Book.Sent() == 4 && Book.Bad() == 2, "one sent before the answer is counted, and not blamed");
	Book.Heard({ 4 }, 9, Dear);
	Book.Heard({ 3 }, 8, Dear);
	Check(Book.Sent() == 4 && Book.Bad() == 2, "an answer about another pair changes nothing");
	Book.Heard({ 3 }, 9, Dear);
	Book.Heard({ 3 }, 9, Good);
	Check(Book.Sent() == 4 && Book.Bad() == 3, "its own answer, once it is there, is its word for good");
	Book.Took({}, 9, &Dear);
	Book.Took({ 5 }, -1, &Dear);
	Check(Book.Sent() == 4, "nobody sent, or at nobody: no attack");
	std::printf("land odds: %d checked, %d failed\n", Checked, Failed);
	return Failed ? 1 : 0;
}
