// How each of the player's fights is going (Battle/LandFares, release 2, row fares), held in the cloud. By hand: what the
// word is told from, who gets none (guns, support teams, an enemy he has not met, a fight just begun), that it does not
// flicker, that a battle placed again is read afresh, the sentence by the pointer. Then whether the word comes true, over
// the battles fares-battles.ts wrote: of two units in a fight, which one runs first; how long before a unit runs the word
// is there, against the rules' own first word of trouble; and how often a card changes its word.
// Usage: land_fares_test [battles file ...]

#include "Battle/LandFares.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Failed = 0, Held = 0;

	void Check(bool bOk, const std::string& What)
	{
		++Held;
		if (!bOk)
		{
			++Failed;
			std::printf("FAIL: %s\n", What.c_str());
		}
	}

	LandFeed::Block Block(int Id, int Side, const char* Kind, const char* Team = "")
	{
		LandFeed::Block B;
		B.Id = Id;
		B.Side = Side;
		B.Kind = Kind;
		B.Team = Team;
		return B;
	}

	LandFeed::Recording Field()
	{
		LandFeed::Recording Rec;
		Rec.bLive = true;
		Rec.Me = 0;
		Rec.Limit = 360.0;
		Rec.Blocks = { Block(1, 0, "inf"), Block(2, 0, "arm"), Block(3, 0, "art"), Block(4, 0, "inf", "mg"), Block(11, 1, "inf"), Block(12, 1, "arm"), Block(13, 1, "inf") };
		return Rec;
	}

	LandFeed::Unit Unit(int Id, int Side, double Mor, int Engaged = -1, const char* State = "steady")
	{
		LandFeed::Unit U;
		U.Id = Id;
		U.Side = Side;
		U.Mor = Mor;
		U.Engaged = Engaged;
		U.State = State;
		return U;
	}

	void View(LandFeed::Recording& Rec, double T, const std::vector<LandFeed::Unit>& Units)
	{
		LandFeed::View V;
		V.T = T;
		V.Units = Units;
		Rec.Views.push_back(V);
		Rec.Fought = std::max(Rec.Fought, T);
	}

	LandFares::Word Says(const LandFares::Book& Book, int Block, double T)
	{
		const LandFares::Fare* F = Book.Of(Block, T);
		return F ? F->Says : LandFares::Word::Even;
	}

	void ByHand()
	{
		using LandFares::Word;
		// (his 1st gives way a hundredth a second, the enemy's 11th holds: losing; his 2nd the other way round: winning)
		{
			LandFeed::Recording Rec = Field();
			LandFares::Book Book;
			for (int K = 0; K <= 30; ++K)
			{
				const double T = 100.0 + K, Gone = 0.012 * K;
				View(Rec, T, { Unit(1, 0, 0.88 - Gone, 11), Unit(2, 0, 0.88 - 0.1 * Gone, 12), Unit(3, 0, 0.88, 11), Unit(4, 0, 0.88, 11),
					Unit(11, 1, 0.85 - 0.1 * Gone, 1), Unit(12, 1, 0.8 - 1.4 * Gone, 2), Unit(13, 1, 0.88, 1) });
				Book.Read(Rec);
				if (T < 100.0 + LandFares::Book::Least) Check(Says(Book, 1, T) == Word::Even && Says(Book, 2, T) == Word::Even, "nothing is said of a fight in its first seconds");
			}
			Check(Says(Book, 1, 130.0) == Word::Losing, "a unit whose heart goes while the enemy's holds is losing");
			Check(Says(Book, 2, 130.0) == Word::Winning, "and the other way round it is winning");
			Check(!Book.Of(3, 130.0) && !Book.Of(4, 130.0), "guns and support teams get no word");
			Check(!Book.Of(11, 130.0), "nor do the enemy's units");
			Check(!Book.Of(1, 99.0), "nothing before the first view");
			const LandFares::Fare* F = Book.Of(1, 130.4);
			Check(F && F->Foe == 11 && F->On == 2 && F->With == 0, "it knows whom it fights and how many are on it, guns and teams left out");
			Check(Book.Turns().size() == 1 && Book.Turns()[0].Unit == 1 && Book.Turns()[0].T >= 104.0 && Book.Turns()[0].T < 130.0, "the turn for the worse is told once");
			const size_t Were = Book.Turns().size();
			Book.Read(Rec);
			Check(Book.Turns().size() == Were, "nothing new read, nothing new told");
			Rec.Views.resize(3);
			Rec.Fought = 102.0;
			Book.Read(Rec);
			Check(Book.Turns().empty() && Says(Book, 1, 102.0) == Word::Even, "a battle whose men were placed again is read afresh");
		}
		// (an enemy he has not met, or only its fire: no word; and once met, what it lost before he saw it is not told)
		{
			LandFeed::Recording Rec = Field();
			LandFares::Book Book;
			for (int K = 0; K <= 20; ++K)
			{
				LandFeed::Unit Foe = Unit(11, 1, 0.9 - 0.02 * K, 1);
				Foe.bKnown = K >= 10;
				if (!Foe.bKnown) Foe.Mor = 1.0;
				LandFeed::Unit Shy = Unit(12, 1, 0.9 - 0.02 * K, 2);
				Shy.bVague = true;
				View(Rec, 50.0 + K, { Unit(1, 0, 0.88, 11), Unit(2, 0, 0.88, 12), Foe, Shy });
				Book.Read(Rec);
				if (K < 10) Check(!Book.Of(1, 50.0 + K), "no word on a fight with an enemy he has not met");
				else if (K < 14) Check(Says(Book, 1, 50.0 + K) == Word::Even, "nor in the first seconds after he met it");
				Check(!Book.Of(2, 50.0 + K), "nor with one only its fire has shown");
			}
			Check(Says(Book, 1, 70.0) == Word::Winning, "once he sees it give way, his unit is winning");
		}
		// (a lead that sways about the line where the word begins: the word stands until the fight has come back)
		{
			LandFeed::Recording Rec = Field();
			LandFares::Book Book;
			int Changes = 0;
			Word Was = Word::Even;
			double Mor = 0.88;
			for (int K = 0; K <= 60; ++K)
			{
				Mor -= K % 8 < 4 ? 0.0060 : 0.0045;
				View(Rec, 100.0 + K, { Unit(1, 0, Mor, 11), Unit(11, 1, 0.7 - 0.0015 * K, 1) });
				Book.Read(Rec);
				const Word Now = Says(Book, 1, 100.0 + K);
				Changes += Now != Was ? 1 : 0;
				Was = Now;
			}
			Check(Was == Word::Losing && Changes == 1, "a word once said does not flicker");
		}
		// (running, or its enemy running: no fight any more)
		{
			LandFeed::Recording Rec = Field();
			LandFares::Book Book;
			for (int K = 0; K <= 15; ++K) View(Rec, 10.0 + K, { Unit(1, 0, 0.8 - 0.03 * K, 11, K < 12 ? "steady" : "routing"), Unit(11, 1, 0.8, 1) });
			Book.Read(Rec);
			Check(Says(Book, 1, 21.0) == Word::Losing && !Book.Of(1, 24.0), "a unit that runs is in no fight");
			Rec.bLive = false;
			LandFares::Book Film;
			Film.Read(Rec);
			Check(!Film.Of(1, 21.0), "a film of a battle says nothing");
		}
		// (the key N's moments: a fight that turns bad is one, offered while it is so and not once the fight has come back; the
		// same unit again soon, or another right after it, rings no second bell)
		{
			LandFeed::Recording Rec = Field();
			LandFares::Book Book;
			LandMoments::Book Moments;
			auto Offered = [&](double T)
			{
				const int Here = Moments.Here(Rec, T);
				return Here >= 0 && Moments.All()[static_cast<size_t>(Here)].What == LandMoments::Kind::Losing ? Moments.All()[static_cast<size_t>(Here)].Unit : -1;
			};
			auto Count = [&]()
			{
				int N = 0;
				for (const LandMoments::Moment& M : Moments.All()) N += M.What == LandMoments::Kind::Losing ? 1 : 0;
				return N;
			};
			double Mine = 0.88, Theirs = 0.85, Other = 0.88, TurnedAt = -1.0, BackAt = -1.0;
			bool bOfferedAll = true, bNoneAfter = true;
			for (int K = 0; K <= 70; ++K)
			{
				const double T = 100.0 + K;
				// (his 1st gives way for ten seconds, then the enemy does; his 2nd begins to give way three seconds after the
				// 1st; from the 26th second the 1st gives way again)
				if (K < 10 || K >= 26) Mine -= 0.014;
				else Theirs -= 0.02;
				if (K >= 3) Other -= 0.014;
				View(Rec, T, { Unit(1, 0, Mine, 11), Unit(2, 0, Other, 12), Unit(11, 1, Theirs, 1), Unit(12, 1, 0.85, 2) });
				Moments.Read(Rec);
				Book.Read(Rec);
				Book.Tell(Moments, Rec, T);
				const bool bLosing = Says(Book, 1, T) == Word::Losing;
				if (bLosing && TurnedAt < 0.0) TurnedAt = T;
				if (!bLosing && TurnedAt >= 0.0 && BackAt < 0.0) BackAt = T;
				if (TurnedAt >= 0.0 && BackAt < 0.0) bOfferedAll = bOfferedAll && Offered(T) == 1;
				if (BackAt >= 0.0 && K < 26) bNoneAfter = bNoneAfter && Offered(T) != 1;
			}
			Check(TurnedAt >= 104.0 && BackAt > TurnedAt && BackAt - TurnedAt < 15.0, "the fight by hand turns bad and comes back");
			Check(bOfferedAll, "a fight that has turned bad is offered while it is so");
			Check(bNoneAfter, "and no longer once it has come back");
			Check(Says(Book, 2, 125.0) == Word::Losing && Says(Book, 1, 170.0) == Word::Losing && Book.Turns().size() == 3, "his 2nd is losing too, and his 1st again later");
			Check(Count() == 1, "one bell for all of it: not the next unit within seconds, not the same unit again within the minute");
			Book.Tell(Moments, Rec, 170.0);
			Check(Count() == 1, "told again, nothing new");
		}
		Check(LandFares::Lead(0.8, 0.05, 0.8, 0.05) == 0.0, "alike in everything: even");
		Check(std::fabs(LandFares::Lead(0.8, 0.09, 0.6, 0.03) + LandFares::Lead(0.6, 0.03, 0.8, 0.09)) < 1e-12, "the same fight from the other side is the other way round");
		Check(std::isfinite(LandFares::Lead(0.0, 0.5, 1.0, 0.0)) && std::isfinite(LandFares::Lead(1.0, -0.1, 0.1, 0.0)), "no heart left, none lost, some come back: still a number");
		Check(std::string(LandFares::Name(Word::Losing)) == "LOSING" && std::string(LandFares::Name(Word::Winning)) == "WINNING" && std::string(LandFares::Name(Word::Even)).empty(), "the words");
		Check(LandFares::Sentence({ 1, Word::Losing, 11, 3, 0 }, "12th Rifle") == "Losing its fight with the 12th Rifle. Two more enemy units fire on it.", "the sentence of a fight against odds");
		Check(LandFares::Sentence({ 1, Word::Winning, 11, 1, 0 }, "12th Rifle", true) == "Its fight is with the 12th Rifle, who are giving way too.", "a shaken unit is never told that it is winning");
		Check(LandFares::Sentence({ 1, Word::Winning, 11, 1, 1 }, "12th Rifle") == "Winning its fight with the 12th Rifle. One of your other units helps.", "of one going well");
		Check(LandFares::Sentence({ 1, Word::Even, 11, 2, 2 }, "") == "In an even fight with the enemy. One more enemy unit fires on it. Two of your other units help.", "and of an even one, the enemy's name not known");
	}

	struct Tally
	{
		int Battles = 0, Told[3] = { 0, 0, 0 }, HisFirst[3] = { 0, 0, 0 }, FoeFirst[3] = { 0, 0, 0 };
		int Ran = 0, RanUnsaid = 0, Changes = 0;
		int Turns = 0, Bells = 0, MostBells = 0;
		double Fought = 0.0;
		std::vector<double> Ahead, ShakenAhead;
	};

	/** One battle as the screen would have had it, a view at a time; then who ran first after each word. */
	void Count(const LandFeed::Recording& Whole, Tally& All)
	{
		LandFeed::Recording Rec = Whole;
		Rec.Views.clear();
		LandFares::Book Book;
		LandMoments::Book Moments;
		std::map<int, double> RanAt, ShookAt, SaidFrom;
		std::map<int, LandFares::Word> Was;
		// (the rule `cracks`: from when an army comes apart its units run for its sake, not for a fight they are losing)
		double Apart = 1.0e9;
		for (const LandFeed::Event& E : Whole.Events)
		{
			if (E.What == "land:cracks") Apart = std::min(Apart, E.T);
		}
		for (const LandFeed::View& V : Whole.Views)
		{
			if (V.T >= Apart) break;
			Rec.Views.push_back(V);
			Rec.Fought = V.T;
			Book.Read(Rec);
			Book.Tell(Moments, Rec, V.T);
			for (const LandFeed::Unit& U : V.Units)
			{
				if (U.State != "steady" && U.State != "wavering") RanAt.insert({ U.Id, V.T });
				if (U.State != "steady") ShookAt.insert({ U.Id, V.T });
				else ShookAt.erase(U.Id);
				const LandFares::Fare* F = Book.Of(U.Id, V.T);
				if (!F)
				{
					if (!RanAt.count(U.Id)) SaidFrom.erase(U.Id);
					Was.erase(U.Id);
					continue;
				}
				All.Fought += 1.0;
				if (Was.count(U.Id) && Was[U.Id] != F->Says) ++All.Changes;
				Was[U.Id] = F->Says;
				if (F->Says != LandFares::Word::Losing) SaidFrom.erase(U.Id);
				else SaidFrom.insert({ U.Id, V.T });
			}
		}
		++All.Battles;
		int Bells = 0;
		for (const LandMoments::Moment& M : Moments.All()) Bells += M.What == LandMoments::Kind::Losing ? 1 : 0;
		All.Turns += static_cast<int>(Book.Turns().size());
		All.Bells += Bells;
		All.MostBells = std::max(All.MostBells, Bells);
		for (const LandFeed::View& V : Whole.Views)
		{
			if (V.T >= Apart) break;
			if (static_cast<int>(V.T) % 5 != 0) continue;
			for (const LandFeed::Unit& U : V.Units)
			{
				const LandFares::Fare* F = U.Side == Whole.Me ? Book.Of(U.Id, V.T) : nullptr;
				if (!F) continue;
				const int Which = static_cast<int>(F->Says);
				const double His = RanAt.count(U.Id) ? RanAt[U.Id] : 1e9, Foe = RanAt.count(F->Foe) ? RanAt[F->Foe] : 1e9;
				++All.Told[Which];
				All.HisFirst[Which] += His < Foe && His - V.T <= 90.0 ? 1 : 0;
				All.FoeFirst[Which] += Foe < His && Foe - V.T <= 90.0 ? 1 : 0;
			}
		}
		for (const auto& [Id, T] : RanAt)
		{
			const LandFeed::Block* B = Whole.BlockOf(Id);
			if (!B || B->Side != Whole.Me || B->Kind == "art" || B->Kind == "fort" || !B->Team.empty()) continue;
			++All.Ran;
			if (SaidFrom.count(Id)) All.Ahead.push_back(T - SaidFrom[Id]);
			else ++All.RanUnsaid;
			All.ShakenAhead.push_back(T - ShookAt[Id]);
		}
	}

	double Middle(std::vector<double> Of)
	{
		if (Of.empty()) return 0.0;
		std::sort(Of.begin(), Of.end());
		return Of[Of.size() / 2];
	}

	void Fought(const std::vector<std::string>& Files)
	{
		Tally All;
		for (const std::string& File : Files)
		{
			std::ifstream In(File);
			LandFeed::Recording Rec;
			for (std::string Line, What; std::getline(In, Line);)
			{
				std::istringstream Row(Line);
				Row >> What;
				if (What == "battle")
				{
					if (!Rec.Views.empty()) Count(Rec, All);
					Rec = LandFeed::Recording();
					Rec.bLive = true;
					std::string Named;
					Row >> Named >> Rec.Me;
				}
				else if (What == "unit")
				{
					LandFeed::Block B;
					Row >> B.Id >> B.Side >> B.Kind >> B.Team;
					if (B.Team == "-") B.Team.clear();
					Rec.Blocks.push_back(B);
				}
				else if (What == "view")
				{
					Rec.Views.push_back({});
					Row >> Rec.Views.back().T;
				}
				else if (What == "cracks")
				{
					LandFeed::Event E;
					E.What = "land:cracks";
					Row >> E.T;
					Rec.Events.push_back(E);
				}
				else if (What == "at")
				{
					LandFeed::Unit U;
					int Met = 1, Vague = 0;
					Row >> U.Id >> U.Side >> U.State >> U.Mor >> U.Engaged >> Met >> Vague;
					U.bKnown = Met == 1;
					U.bVague = Vague == 1;
					Rec.Views.back().Units.push_back(U);
				}
			}
			if (!Rec.Views.empty()) Count(Rec, All);
		}
		static const char* const Words[] = { "even", "WINNING", "LOSING" };
		std::printf("%d battles\n", All.Battles);
		for (int K = 0; K < 3; ++K)
		{
			std::printf("  %-8s said %5d times: within 90 battle seconds the enemy ran first %3.0f in 100, his unit %3.0f\n", Words[K], All.Told[K],
				100.0 * All.FoeFirst[K] / std::max(1, All.Told[K]), 100.0 * All.HisFirst[K] / std::max(1, All.Told[K]));
		}
		std::printf("  %d of his units ran: LOSING stood on the card %.0f battle seconds before (the middle one), SHAKEN %.0f; %d ran with no such word\n", All.Ran, Middle(All.Ahead), Middle(All.ShakenAhead), All.RanUnsaid);
		std::printf("  a card in a fight changes its word every %.0f battle seconds\n", All.Fought / std::max(1, All.Changes));
		std::printf("  a battle has %.1f fights of his that turn bad; the key N is offered %.1f of them (%d at most)\n", static_cast<double>(All.Turns) / std::max(1, All.Battles),
			static_cast<double>(All.Bells) / std::max(1, All.Battles), All.MostBells);
		const int Win = static_cast<int>(LandFares::Word::Winning), Lose = static_cast<int>(LandFares::Word::Losing);
		Check(All.Battles >= 20 && All.Told[Win] > 200 && All.Told[Lose] > 200, "enough fights to go by");
		Check(All.FoeFirst[Win] > 12 * All.HisFirst[Win], "WINNING comes true: the enemy runs first, not his unit");
		// (12 to 1 without the rule `cracks`, 9 to 1 with it: an army near its breaking point frays, and some of its units
		// waver and run whatever their own fight, 26 December 2026)
		Check(All.HisFirst[Lose] > 8 * All.FoeFirst[Lose], "LOSING comes true: his unit runs first, not the enemy");
		Check(All.HisFirst[Lose] * 10 > All.Told[Lose] * 3, "and it means something: three in ten and more run within 90 seconds");
		Check(Middle(All.Ahead) > 1.5 * Middle(All.ShakenAhead), "it is there half as long again before a unit runs as the first word of trouble");
		Check(All.RanUnsaid * 5 < All.Ran, "few units run with no such word");
		Check(All.Fought > 20.0 * All.Changes, "a card keeps its word long enough to read");
	}
}

int main(int Argc, char** Argv)
{
	ByHand();
	if (Argc > 1) Fought(std::vector<std::string>(Argv + 1, Argv + Argc));
	std::printf("%s: %d of %d checks\n", Failed ? "FAIL" : "PASS", Held - Failed, Held);
	return Failed ? 1 : 0;
}
