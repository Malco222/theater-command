// A live land battle's pieces read both ways side by side (the speed switch tc.Speed.PlainPiece: LandFeed::AppendDelta's
// bQuick): the battle grown piece by piece through the tree, as before, and through the quick reader, which takes a
// piece's two long lists of plain numbers as they go. After every piece the two battles must be the same in every
// field (the structs' own ==, every member), what each piece added the same, and a piece refused must be refused both
// ways in the same words, with the battle left the same. Early in the battle, where a copy of it is still small, real
// pieces are spoiled (cut short, one character changed) and pieces made wrong or odd by hand are read, each both ways
// into copies of the battle as it then stands.
//
// Usage: land_piece_test <folder with header.json and deltas.jsonl> [the whole battle compared every N pieces, default 1]
//   (what each piece added is compared after every piece whatever N is; the whole battle also after the last)
// Built and run by run.sh.
#include "Battle/LandFeed.h"
#include "Battle/LandJson.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

namespace
{
	int Failures = 0;

	void Check(bool bOk, const std::string& What)
	{
		if (!bOk)
		{
			++Failures;
			if (Failures <= 20) std::printf("  FAILED: %s\n", What.c_str());
		}
	}

	double Now()
	{
		return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	/** What a piece added, the same but for how it was read. */
	bool SameGrown(LandFeed::Grown A, const LandFeed::Grown& B)
	{
		A.bPlain = B.bPlain;
		return A == B;
	}

	/** One text read both ways into copies of the same battle: the same answer, the same words, the same battle after.
	 * Returns whether it was read (both ways), and through OutPlain whether the quick reader took it itself. */
	bool Both(const std::string& Text, LandFeed::Recording& Tree, LandFeed::Recording& Quick, const std::string& What, bool* OutPlain = nullptr)
	{
		LandFeed::Grown GT, GQ;
		std::string ET, EQ;
		const bool bT = LandFeed::AppendDelta(Text, Tree, GT, ET, false);
		const bool bQ = LandFeed::AppendDelta(Text, Quick, GQ, EQ, true);
		Check(bT == bQ, What + ": read by one way and refused by the other (tree " + (bT ? "read" : ET) + ", quick " + (bQ ? "read" : EQ) + ")");
		Check(ET == EQ, What + ": refused in other words (tree \"" + ET + "\", quick \"" + EQ + "\")");
		if (bT && bQ) Check(SameGrown(GT, GQ), What + ": what the piece added differs");
		Check(Tree == Quick, What + ": the battle differs after it");
		Check(!GT.bPlain, What + ": the tree's way says it read as it went");
		if (OutPlain) *OutPlain = bQ && GQ.bPlain;
		return bT && bQ;
	}
	int HandCount = 0, HandRead = 0, HandPlain = 0, Spoiled = 0, SpoiledRead = 0;

	/** Pieces made by hand, each read both ways into copies of the battle as it stands. */
	void ByHand(const LandFeed::Recording& Tree, const LandFeed::Recording& Quick)
	{
		const int N = static_cast<int>(Tree.Tracks.size());
		const std::string Next = std::to_string(N);
		char Buf[64];
		std::snprintf(Buf, sizeof Buf, "%.3f", Tree.Fought + 0.5);
		const std::string T1 = Buf;
		std::snprintf(Buf, sizeof Buf, "%.3f", Tree.Fought + 1.0);
		const std::string T2 = Buf;
		struct Made { const char* What; std::string Text; bool bRead; bool bPlain; };
		std::vector<Made> Hand;
		if (N > 2)
		{
			const std::string Head = "{\"t\":" + T1 + ",";
			const std::string Rest = ",\"rounds\":[],\"events\":[],\"views\":[],\"phases\":[],\"contact\":null}";
			Hand = {
				{ "a plain piece", Head + "\"men\":[{\"n\":0,\"at\":[[" + T1 + ",1.5,-2.25,0.5]]},{\"n\":1,\"at\":[]}],\"tails\":[2,3.5,4.5,-1.25]" + Rest, true, true },
				{ "spaces and new lines between everything", "\n { \"t\" : " + T1 + " ,\r\n\t\"men\" : [ { \"n\" : 0 , \"at\" : [ [ " + T1 + " , 1.5 , -2.25 , 0.5 ] ] } ] , \"tails\" : [ 2 , 3.5 , 4.5 , -1.25 ] , \"rounds\" : [ ] }\n ", true, true },
				{ "the lists before the time, tails before men", "{\"tails\":[2,3.5,4.5,-1.25],\"men\":[{\"at\":[[" + T1 + ",1.5,-2.25,0.5]],\"n\":0}],\"t\":" + T1 + "}", true, true },
				{ "no tails at all", Head + "\"men\":[{\"n\":0,\"at\":[[" + T1 + ",7,8,9]]}]}", true, true },
				{ "no men in it", Head + "\"men\":[],\"tails\":[]}", true, true },
				{ "short points, a long one, and exponents", Head + "\"men\":[{\"n\":0,\"at\":[[" + T1 + "],[" + T2 + ",1e1,-2.5E-1],[" + T2 + ",1,2,3,4,5]]},{\"n\":1,\"at\":[[]]}],\"tails\":[2,1e-3,-0,0.0]}", true, true },
				{ "tails that do not fill the last four", Head + "\"men\":[],\"tails\":[2,3.5,4.5,-1.25,1,9]}", true, true },
				{ "a man with a change and one with a shot beside plain ones", Head + "\"men\":[{\"n\":0,\"at\":[[" + T1 + ",1,2,3]]},{\"n\":1,\"at\":[[" + T1 + ",4,5,6]],\"ch\":[[" + T1 + ",\"prone\",\"none\"]]},{\"n\":2,\"s\":[" + T1 + "]},{\"n\":0,\"at\":[[" + T2 + ",1,2,3]]}],\"tails\":[1,4,5,6]}", true, true },
				{ "a man told twice in one piece", Head + "\"men\":[{\"n\":0,\"at\":[[" + T1 + ",1,2,3]]},{\"n\":0,\"at\":[[" + T1 + ",3,2,1]]}],\"tails\":[0,5,5,5,0,6,6,6]}", true, true },
				{ "his number and his points told twice in one man", Head + "\"men\":[{\"n\":0,\"n\":1,\"at\":[[" + T1 + ",1,2,3]],\"at\":[[" + T1 + ",9,9,9]]}],\"tails\":[]}", true, true },
				{ "a new track in its turn", Head + "\"men\":[{\"n\":" + Next + ",\"b\":" + std::to_string(Tree.Blocks.empty() ? 1 : Tree.Blocks.front().Id) + ",\"k\":0,\"r\":\"rifle\",\"at\":[[" + T1 + ",1,2,0]]}],\"tails\":[" + Next + ",1,2,0]}", true, true },
				{ "a number with a fraction for a man", Head + "\"men\":[{\"n\":0.4,\"at\":[[" + T1 + ",1,2,3]]},{\"n\":1.5,\"at\":[[" + T1 + ",1,2,3]]}],\"tails\":[1.6,1,1,1]}", true, true },
				{ "a reset", "{\"t\":0,\"reset\":true,\"men\":[],\"tails\":[]}", true, true },
				// refused, and in the tree's words
				{ "a track out of turn", Head + "\"men\":[{\"n\":" + std::to_string(N + 5) + ",\"b\":1,\"k\":0,\"r\":\"rifle\",\"at\":[[" + T1 + ",1,2,0]]}],\"tails\":[]}", false, false },
				{ "a plain man out of turn", Head + "\"men\":[{\"n\":0,\"at\":[[" + T1 + ",1,2,3]]},{\"n\":" + std::to_string(N + 5) + ",\"at\":[[" + T1 + ",1,2,0]]}],\"tails\":[]}", false, false },
				{ "a new track without who it is", Head + "\"men\":[{\"n\":" + Next + ",\"at\":[[" + T1 + ",1,2,0]]}],\"tails\":[]}", false, false },
				{ "a man below nought", Head + "\"men\":[{\"n\":-1,\"at\":[[" + T1 + ",1,2,0]]}],\"tails\":[]}", false, false },
				{ "a tail for a track that is not", Head + "\"men\":[{\"n\":0,\"at\":[[" + T1 + ",1,2,3]]}],\"tails\":[0,1,1,1," + std::to_string(N + 7) + ",1,1,1]}", false, false },
				{ "a tail below nought", Head + "\"men\":[],\"tails\":[-3,1,1,1]}", false, false },
				{ "no time", "{\"men\":[],\"tails\":[]}", false, false },
				{ "no men", Head + "\"tails\":[]}", false, false },
				{ "men not a list", Head + "\"men\":{\"n\":0},\"tails\":[]}", false, false },
				{ "the time a word", "{\"t\":\"now\",\"men\":[],\"tails\":[]}", false, false },
				{ "cut short", Head + "\"men\":[{\"n\":0,\"at\":[[" + T1 + ",1,2", false, false },
				{ "cut short in the tails", Head + "\"men\":[],\"tails\":[0,1,1", false, false },
				{ "text after the end", Head + "\"men\":[],\"tails\":[]} x", false, false },
				{ "a comma too many in the tails", Head + "\"men\":[],\"tails\":[0,1,1,1,]}", false, false },
				{ "a comma too many in the men", Head + "\"men\":[{\"n\":0,\"at\":[[" + T1 + ",1,2,3]]},],\"tails\":[]}", false, false },
				{ "a bad number in a point", Head + "\"men\":[{\"n\":0,\"at\":[[" + T1 + ",-,2,3]]}],\"tails\":[]}", false, false },
				{ "a word among the tails", Head + "\"men\":[],\"tails\":[0,1,1,1,\"x\",2,2,2,1,3,3,3]}", false, false },
				{ "a bad exponent in the tails", Head + "\"men\":[],\"tails\":[0,1e,1,1]}", false, false },
				{ "a number with a plus", Head + "\"men\":[],\"tails\":[0,+1,1,1]}", false, false },
				{ "a bare word in a man", Head + "\"men\":[{\"n\":0,\"at\":[[" + T1 + ",1,2,3]],\"ch\":nope}],\"tails\":[]}", false, false },
				{ "a bare word at the root", Head + "\"men\":[],\"tails\":[],\"contact\":nope}", false, false },
				{ "a string never closed", Head + "\"men\":[],\"tails\":[],\"word\":\"open}", false, false },
				{ "brackets that do not pair", Head + "\"men\":[],\"tails\":[],\"views\":[{]}}", false, false },
				{ "nothing at all", "", false, false },
				{ "a list for the piece", "[]", false, false },
				// read, but only by the tree: the quick reader must not take what it does not know for plain
				{ "the men told twice", Head + "\"men\":[{\"n\":0,\"at\":[[" + T1 + ",1,2,3]]}],\"men\":[{\"n\":1,\"at\":[[" + T1 + ",4,5,6]]}],\"tails\":[]}", true, false },
				{ "the tails told twice", Head + "\"men\":[],\"tails\":[0,1,1,1],\"tails\":[1,2,2,2]}", true, false },
				{ "the time told twice", Head + "\"t\":" + T2 + ",\"men\":[],\"tails\":[]}", true, false },
				{ "a point that ends in its point, as the tree's reader allows", Head + "\"men\":[{\"n\":0,\"at\":[[" + T1 + ",1.,2,3]]}],\"tails\":[]}", true, true },
				{ "a track's number in quotes among the tails", Head + "\"men\":[],\"tails\":[0,1,1,1,\"1\",2,2,2]}", true, false },
				{ "a number in quotes for a man", Head + "\"men\":[{\"n\":\"1\",\"at\":[[" + T1 + ",1,2,3]]}],\"tails\":[]}", true, true },
				{ "the tails not a list", Head + "\"men\":[],\"tails\":null}", true, false },
				{ "a name with an escape in it", Head + "\"men\":[],\"tails\":[],\"m\\u0065n\":7}", true, false },
			};
		}
		for (const Made& M : Hand)
		{
			LandFeed::Recording A = Tree, B = Quick;
			bool bPlain = false;
			const bool bRead = Both(M.Text, A, B, M.What, &bPlain);
			Check(bRead == M.bRead, std::string(M.What) + (M.bRead ? ": refused, and should be read" : ": read, and should be refused"));
			if (bRead) Check(bPlain == M.bPlain, std::string(M.What) + (M.bPlain ? ": handed to the tree, and is plain" : ": read as it went, and is not plain"));
			HandRead += bRead ? 1 : 0;
			HandPlain += bPlain ? 1 : 0;
		}
		HandCount = static_cast<int>(Hand.size());
	}

	/** A real piece spoiled, before it is read itself: cut short at many places, and one character changed at many
	 * places. Whatever each way makes of them, they must make the same: read or refused, the words, the battle after. */
	void Spoil(const std::string& Piece, const LandFeed::Recording& Tree, const LandFeed::Recording& Quick)
	{
		const size_t Step = std::max<size_t>(1, Piece.size() / 41);
		for (size_t At = 1; At < Piece.size() && Failures <= 20; At += Step)
		{
			{
				LandFeed::Recording A = Tree, B = Quick;
				SpoiledRead += Both(Piece.substr(0, At), A, B, "a real piece cut at " + std::to_string(At)) ? 1 : 0;
				++Spoiled;
			}
			for (const char C : { ',', ']', '}', '[', '{', '"', 'x', '-', ' ', ':', '\\' })
			{
				if (Piece[At] == C) continue;
				std::string Text = Piece;
				Text[At] = C;
				LandFeed::Recording A = Tree, B = Quick;
				SpoiledRead += Both(Text, A, B, std::string("a real piece with '") + C + "' at " + std::to_string(At)) ? 1 : 0;
				++Spoiled;
			}
		}
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2)
	{
		std::printf("usage: land_piece_test <folder with header.json and deltas.jsonl> [compare the whole battle every N pieces]\n");
		return 2;
	}
	const std::string Folder = Argv[1];
	const int Every = std::max(1, Argc > 2 ? std::atoi(Argv[2]) : 1);
	std::string HeaderText, Error;
	if (!LandJson::ReadFile(Folder + "/header.json", HeaderText))
	{
		std::printf("cannot read %s/header.json\n", Folder.c_str());
		return 2;
	}
	LandFeed::Recording Tree, Quick;
	if (!LandFeed::ReadRecording(HeaderText, Tree, Error) || !LandFeed::ReadRecording(HeaderText, Quick, Error))
	{
		std::printf("header: %s\n", Error.c_str());
		return 1;
	}
	Check(Tree == Quick, "the two battles begin the same");

	std::ifstream In(Folder + "/deltas.jsonl");
	if (!In)
	{
		std::printf("cannot read %s/deltas.jsonl\n", Folder.c_str());
		return 2;
	}
	bool bHandDone = false;
	std::string Line;
	int Pieces = 0, Plain = 0, Refused = 0;
	double MsTree = 0.0, MsQuick = 0.0, MostTree = 0.0, MostQuick = 0.0, Bytes = 0.0;
	while (std::getline(In, Line))
	{
		if (Line.empty()) continue;
		++Pieces;
		Bytes += static_cast<double>(Line.size());
		// (the battle is still small: this piece spoiled in copies of it, before it is read itself)
		if (Pieces == 3 || Pieces == 7 || Pieces == 13) Spoil(Line, Tree, Quick);
		LandFeed::Grown GT, GQ;
		std::string ET, EQ;
		// (timed in turn about, so neither way always finds the piece's text warm from the other)
		bool bT = false, bQ = false;
		double T1 = 0.0, T2 = 0.0;
		for (int Turn = 0; Turn < 2; ++Turn)
		{
			const double At = Now();
			if ((Turn == 0) == (Pieces % 2 == 0)) { bT = LandFeed::AppendDelta(Line, Tree, GT, ET, false); T1 = Now() - At; }
			else { bQ = LandFeed::AppendDelta(Line, Quick, GQ, EQ, true); T2 = Now() - At; }
		}
		MsTree += T1;
		MsQuick += T2;
		MostTree = std::max(MostTree, T1);
		MostQuick = std::max(MostQuick, T2);
		const std::string What = "piece " + std::to_string(Pieces);
		Check(bT == bQ, What + ": read by one way and refused by the other (tree " + (bT ? "read" : ET) + ", quick " + (bQ ? "read" : EQ) + ")");
		Check(ET == EQ, What + ": refused in other words");
		if (!bT) ++Refused;
		if (bT && bQ)
		{
			Check(SameGrown(GT, GQ), What + ": what the piece added differs");
			Check(!GT.bPlain, What + ": the tree's way says it read as it went");
			Plain += GQ.bPlain ? 1 : 0;
		}
		if (Pieces % Every == 0) Check(Tree == Quick, What + ": the battle differs after it");
		if (Pieces == 13) { ByHand(Tree, Quick); bHandDone = true; }
		if (Failures > 20) break;
	}
	Check(Tree == Quick, "the battle differs after the last piece");
	if (!bHandDone) ByHand(Tree, Quick);
	Check(Pieces > 0, "no pieces in the folder");
	Check(Refused == 0, std::to_string(Refused) + " of the battle's own pieces refused");
	// (the quick reader must know the battle's own pieces: a reader that hands every piece to the tree would pass all else)
	Check(Plain == Pieces - Refused, "only " + std::to_string(Plain) + " of " + std::to_string(Pieces) + " pieces read as they went");
	size_t Points = 0;
	for (const LandFeed::Track& T : Tree.Tracks) Points += T.At.size();
	std::printf("%s: %d pieces to t=%.1f, %.0f KB a piece; %zu tracks, %zu kept points, %zu rounds, %zu events, %zu views\n",
		Tree.Key.c_str(), Pieces, Tree.Fought, Bytes / std::max(1, Pieces) / 1024.0, Tree.Tracks.size(), Points, Tree.Rounds.size(), Tree.Events.size(), Tree.Views.size());
	std::printf("  into a tree %.2f ms a piece (most %.1f); as they go %.2f ms a piece (most %.1f); %d of %d read as they went\n",
		MsTree / std::max(1, Pieces), MostTree, MsQuick / std::max(1, Pieces), MostQuick, Plain, Pieces);

	std::printf("  by hand: %d pieces (%d read, %d of them as they went), %d spoiled real pieces (%d still read): each the same both ways\n",
		HandCount, HandRead, HandPlain, Spoiled, SpoiledRead);
	Check(HandCount > 0, "no piece made by hand was read (a battle of under three tracks)");
	Check(Pieces < 3 || Spoiled > 0, "no real piece spoiled");
	std::printf("%s\n", Failures ? "FAILED" : "OK: a piece read as it goes lays the battle the tree lays, to the bit");
	return Failures ? 1 : 0;
}
