// The battle's moments (Battle/LandMoments, release 2, row nextmoment), held in the cloud. By hand: what is a moment and
// what is not (the guns' first fire, a dispatch with no words, the enemy's own troubles, a clash of a dozen units), which
// one the key goes to, how long each stands, a march that ends where he sent it, a battle placed again. Then the skip
// over live battles, a frame at a time, the rules fighting ahead of the picture as their own thread does, no faster than
// the Mac's: that it never runs past a moment, comes back that much before each, keeps its cover up long enough to read,
// leaves the rules no further ahead than his orders can bear, stops at a key, and how much waiting it saves.
// Usage: land_moments_test [battle folder (header.json, deltas.jsonl) ...]

#include "Battle/LandJson.h"
#include "Battle/LandMoments.h"
#include "Battle/ScreenRest.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <fstream>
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

	LandFeed::Block Block(int Id, int Side, const char* Kind, const char* Name, const char* Team = "")
	{
		LandFeed::Block B;
		B.Id = Id;
		B.Side = Side;
		B.Kind = Kind;
		B.Name = Name;
		B.Team = Team;
		return B;
	}

	LandFeed::Recording Field()
	{
		LandFeed::Recording Rec;
		Rec.bLive = true;
		Rec.Me = 0;
		Rec.Limit = 360.0;
		Rec.Blocks = { Block(1, 0, "inf", "1st Infantry"), Block(2, 0, "arm", "2nd Armored"), Block(3, 0, "art", "3rd Artillery"), Block(4, 0, "inf", "1st Mortars", "mor"),
			Block(11, 1, "inf", "German 11th Infantry"), Block(12, 1, "arm", "German 12th Panzer") };
		return Rec;
	}

	void View(LandFeed::Recording& Rec, double T, const std::vector<LandFeed::Unit>& Units)
	{
		LandFeed::View V;
		V.T = T;
		V.Units = Units;
		Rec.Views.push_back(V);
		Rec.Fought = std::max(Rec.Fought, T);
	}

	LandFeed::Unit Unit(int Id, int Side, const char* State = "steady", int Engaged = -1)
	{
		LandFeed::Unit U;
		U.Id = Id;
		U.Side = Side;
		U.State = State;
		U.Engaged = Engaged;
		U.X = 100.0 * Id;
		U.Y = 50.0 * Id;
		return U;
	}

	void Tell(LandFeed::Recording& Rec, double T, const char* What, int Side, int Block, const char* Text)
	{
		LandFeed::Event E;
		E.T = T;
		E.What = What;
		E.Side = Side == 0 ? "att" : "def";
		E.Unit = Block;
		E.Text = Text;
		Rec.Events.push_back(E);
		Rec.Fought = std::max(Rec.Fought, T);
	}

	void ByHand()
	{
		using LandMoments::Kind;
		{
			LandFeed::Recording Rec = Field();
			Rec.bSetup = true;
			LandMoments::Book Book;
			Book.Read(Rec);
			Check(Book.All().empty(), "nothing is a moment while he places his army");
			Rec.bSetup = false;
			Tell(Rec, 0.0, "contact", 0, 3, "3rd Artillery is in action.");
			Tell(Rec, 0.0, "contact", 0, 4, "1st Mortars is in action.");
			Tell(Rec, 40.0, "contact", 1, 11, "");
			View(Rec, 41.0, { Unit(1, 0), Unit(2, 0), Unit(3, 0, "steady", 11), Unit(11, 1), Unit(12, 1) });
			Book.Read(Rec);
			Check(Book.All().size() == 1 && Book.All()[0].What == Kind::LastMinute && Book.All()[0].T == 300.0, "the guns' first fire, and a dispatch with no words, are no moments; his last minute is");
			Check(Book.IsQuiet(Rec, 41.0), "only his guns in action: quiet");
			Tell(Rec, 60.0, "contact", 0, 1, "1st Infantry is in action.");
			Tell(Rec, 64.0, "contact", 1, 11, "German 11th Infantry is in action.");
			Tell(Rec, 75.0, "contact", 0, 2, "2nd Armored is in action.");
			View(Rec, 76.0, { Unit(1, 0, "steady", 11), Unit(2, 0), Unit(3, 0), Unit(11, 1), Unit(12, 1) });
			Book.Read(Rec);
			Check(Book.All().size() == 2 && Book.All()[0].T == 60.0, "a clash of several units is one moment, and the last minute stands after it");
			Check(!Book.IsQuiet(Rec, 53.0), "a clash seven seconds ahead is not quiet");
			Check(Book.Next(41.0) == 0 && Book.Next(60.0) == 1, "the next moment is the clash, and after it the last minute");
			{
				// (the army broken before it: nobody waits for the last minute of the day)
				LandFeed::Recording Chase = Rec;
				Chase.After = 1;
				Chase.AfterAt = 200.0;
				LandMoments::Book Of;
				Of.Read(Chase);
				Check(Of.Next(60.0) == -1, "no last minute once an army has broken");
			}
			Check(Book.Here(Rec, 61.0) == 0 && Book.Here(Rec, 70.0) == -1, "the clash may be gone to for six seconds");
			Check(!Book.IsQuiet(Rec, 76.0), "one of his in a fight is not quiet");
			Book.See(0, 60.0);
			Check(!Book.IsQuiet(Rec, 58.0), "nor are the seconds before a clash he has been brought to");
			// (its flank, twice in twenty seconds, then its nerve)
			Tell(Rec, 80.0, "flanked", 0, 1, "1st Infantry is hit from the flank.");
			Tell(Rec, 90.0, "wavering", 1, 12, "German 12th Panzer is wavering.");
			Tell(Rec, 100.0, "flanked", 0, 1, "1st Infantry is hit from the flank.");
			View(Rec, 100.0, { Unit(1, 0, "steady", 11), Unit(2, 0), Unit(11, 1), Unit(12, 1, "wavering") });
			Tell(Rec, 100.5, "flanked", 0, 2, "2nd Armored is hit from behind."); // (by far guns: no enemy is within a mile of it)
			Tell(Rec, 101.0, "wavering", 0, 1, "1st Infantry is wavering.");
			Tell(Rec, 102.0, "routing", 1, 12, "German 12th Panzer breaks and runs.");
			View(Rec, 102.0, { Unit(1, 0, "wavering", 11), Unit(2, 0), Unit(11, 1), Unit(12, 1, "routing") });
			{
				// (an army that comes apart: its units run one after another, and the line at the top says so once)
				LandFeed::Recording Cracks = Rec;
				LandMoments::Book Of;
				Of.Read(Cracks);
				const int Before = Of.Here(Cracks, 102.0);
				Check(Before >= 0 && Of.All()[static_cast<size_t>(Before)].What == Kind::Shaken, "his shaken unit may be gone to");
				Tell(Cracks, 101.5, "land:cracks", 0, -1, "Your army is cracking: its units give way one after another.");
				Of = LandMoments::Book();
				Of.Read(Cracks);
				const int After = Of.Here(Cracks, 102.0);
				Check(After >= 0 && Of.All()[static_cast<size_t>(After)].What == Kind::EnemyRuns, "not once his army comes apart; an enemy that runs may");
				Check(Of.Here(Cracks, 101.4) == Of.Here(Rec, 101.4), "and not before it does");
				Cracks.Events.back().Side = "def";
				Of = LandMoments::Book();
				Of.Read(Cracks);
				const int Theirs = Of.Here(Cracks, 102.0);
				Check(Theirs >= 0 && Of.All()[static_cast<size_t>(Theirs)].What == Kind::Shaken, "nor one of theirs, when theirs does");
			}
			View(Rec, 120.0, { Unit(1, 0, "wavering", 11), Unit(2, 0), Unit(11, 1) });
			View(Rec, 121.0, { Unit(1, 0, "steady", 11), Unit(2, 0), Unit(11, 1) });
			Book.Read(Rec);
			int Sides = 0, Shaken = -1, Runs = -1;
			for (size_t K = 0; K < Book.All().size(); ++K)
			{
				const LandMoments::Moment& M = Book.All()[K];
				Sides += M.What == Kind::Side ? 1 : 0;
				if (M.What == Kind::Shaken) Shaken = static_cast<int>(K);
				if (M.What == Kind::EnemyRuns) Runs = static_cast<int>(K);
			}
			Check(Sides == 1, "a unit hit from the side again twenty seconds later is no news, nor one that far guns hit from behind");
			Check(Shaken >= 0 && Runs >= 0, "his unit wavering and an enemy running are moments; an enemy wavering is not");
			Check(Book.Here(Rec, 103.0) == Shaken, "of the two his own unit in trouble comes first");
			Check(LandMoments::Plate(Book.All()[static_cast<size_t>(Shaken)]) == "1ST INFANTRY IS WAVERING", "the plate's words in capitals, with no stop");
			{
				LandFeed::Recording Named;
				Named.Blocks.emplace_back();
				Named.Blocks.back().Name = "Panzer-Regiment 36, 12th Panzer";
				Named.Blocks.back().Short = "Panzer-Regiment 36";
				LandMoments::Moment Flees;
				Flees.Words = "German Panzer-Regiment 36, 12th Panzer breaks and runs.";
				Check(LandMoments::Plate(Flees, &Named) == "GERMAN PANZER-REGIMENT 36 BREAKS AND RUNS", "a regiment by its sign's name, without its division");
				Check(LandMoments::Plate(Flees) == "GERMAN PANZER-REGIMENT 36, 12TH PANZER BREAKS AND RUNS", "with no battle at hand, as told");
			}
			double X = 0.0, Y = 0.0;
			Check(Book.PlaceOf(Rec, Shaken, 103.0, X, Y) && X == 100.0 && Y == 50.0, "it is gone to where its unit stands");
			Check(Book.Here(Rec, 120.5) == Shaken && Book.Here(Rec, 121.5) != Shaken, "it stands as long as the unit wavers, and no longer");
			Book.See(Shaken, 103.0);
			Check(Book.Here(Rec, 103.0) == Runs, "once he has been to it the next is offered");
			Book.See(Runs, 103.0);
			Check(Book.Here(Rec, 103.0) == -1, "and then none");
		}
		{
			// (a fight that dies down and begins again: the lull, and then a moment of its own, which no dispatch tells of)
			LandFeed::Recording Rec = Field();
			LandMoments::Book Book;
			Tell(Rec, 50.0, "contact", 0, 1, "1st Infantry is in action.");
			for (double T = 0.0; T <= 120.0; T += 1.0)
			{
				const bool bFights = (T >= 51.0 && T <= 60.0) || (T >= 64.0 && T <= 70.0) || T >= 100.0;
				View(Rec, T, { Unit(1, 0, "steady", bFights && T < 100.0 ? 11 : -1), Unit(2, 0, "steady", T >= 100.0 ? 11 : -1), Unit(3, 0, "steady", 11), Unit(11, 1) });
			}
			Book.Read(Rec);
			std::vector<double> Shots;
			for (const LandMoments::Moment& M : Book.All())
			{
				if (M.What == Kind::Shots) Shots.push_back(M.T);
			}
			Check(Shots == std::vector<double>({ 50.0, 100.0 }), "a fight begun again after a lull is a moment, one that only draws breath is not");
			Check(Book.Next(80.0) >= 0 && LandMoments::Plate(Book.All()[static_cast<size_t>(Book.Next(80.0))]) == "2ND ARMORED IS IN ACTION", "and it names the unit");
			Check(!Book.IsQuiet(Rec, 62.0) && !Book.IsQuiet(Rec, 77.0) && Book.IsQuiet(Rec, 79.0) && !Book.IsQuiet(Rec, 93.0), "it is quiet once the lull has lasted, till the next fight is near");
		}
		{
			// (an enemy he does not see is never gone to)
			LandFeed::Recording Rec = Field();
			LandMoments::Book Book;
			LandFeed::Unit Hid = Unit(12, 1, "routing");
			Hid.bKnown = false;
			Tell(Rec, 50.0, "routing", 1, 12, "German 12th Panzer breaks and runs.");
			View(Rec, 50.0, { Unit(1, 0), Hid });
			Book.Read(Rec);
			double X = 0.0, Y = 0.0;
			Check(Book.Here(Rec, 51.0) == -1 && !Book.PlaceOf(Rec, 0, 51.0, X, Y), "an enemy his side does not see is not gone to");
		}
		{
			// (a march he ordered ends; one his staff ordered, one broken off by a fight, and one that never got there do not)
			LandFeed::Recording Rec = Field();
			LandMoments::Book Book;
			auto Going = [](int Id, bool bTaken) { LandFeed::Unit U = Unit(Id, 0); U.bTaken = bTaken; U.OrderKind = "move"; U.OrderX = 100.0 * Id; U.OrderY = 50.0 * Id; return U; };
			auto Stands = [](int Id, bool bTaken, int Engaged = -1) { LandFeed::Unit U = Unit(Id, 0, "steady", Engaged); U.bTaken = bTaken; return U; };
			View(Rec, 10.0, { Going(1, true), Going(2, true), Going(3, false), Going(4, true) });
			LandFeed::Unit Short = Stands(4, true);
			Short.X += 300.0;
			View(Rec, 11.0, { Stands(1, true), Stands(2, true, 11), Stands(3, false), Short });
			View(Rec, 12.0, { Stands(1, true), Stands(2, true, 11), Stands(3, false), Short });
			Book.Read(Rec);
			int Arrived = 0, Which = -1;
			for (size_t K = 0; K < Book.All().size(); ++K)
			{
				if (Book.All()[K].What == Kind::Arrived) { ++Arrived; Which = static_cast<int>(K); }
			}
			Check(Arrived == 1 && Book.All()[static_cast<size_t>(Which)].Unit == 1 && Book.All()[static_cast<size_t>(Which)].T == 11.0, "one of his that ends its march where he sent it is a moment, and no other");
			Check(LandMoments::Plate(Book.All()[static_cast<size_t>(Which)]) == "1ST INFANTRY IS WHERE YOU SENT IT", "and says so");
			Check(Book.Here(Rec, 12.0) == Which, "it may be gone to");
			LandFeed::Unit Sent = Stands(1, true);
			Sent.OrderIn = 4.0;
			View(Rec, 13.0, { Sent, Stands(2, true, 11) });
			Book.Read(Rec);
			Check(Book.Here(Rec, 13.0) != Which, "till he gives it another order");
			// (placed again: read afresh, nothing told twice)
			const size_t Were = Book.All().size();
			Book.Read(Rec);
			Check(Book.All().size() == Were, "nothing new read, nothing new told");
			Rec.Views.resize(1);
			Rec.Fought = 10.0;
			Book.Read(Rec);
			Check(Book.All().size() == 1, "a battle whose men were placed again is read afresh");
		}
	}

	/** A live battle played through with the key pressed whenever the plate offers it. Rate: battle seconds of rules a real
	 * second (the Mac: 4 in the hottest fights, 20 before them). */
	void Play(const std::string& Folder, double Rate, bool bWatches = false)
	{
		LandFeed::Recording Rec;
		std::string Header, Error;
		if (!LandJson::ReadFile(Folder + "/header.json", Header) || !LandFeed::ReadRecording(Header, Rec, Error))
		{
			Check(false, Folder + ": " + Error);
			return;
		}
		std::ifstream In(Folder + "/deltas.jsonl");
		std::deque<std::string> Lines;
		for (std::string Line; std::getline(In, Line);)
		{
			if (!Line.empty()) Lines.push_back(Line);
		}
		constexpr double Real = 1.0 / 30.0;
		LandMoments::Book Book;
		LandMoments::Skip Skip;
		ScreenRest::QuietPass Hands; // (one who only watches: the row quietpass presses the key for him)
		double Quiet = 0.0;
		LandFeed::Grown Grown;
		double Battle = 0.0, Spent = 0.0, Due = 0.0, Waited = 0.0, MostLead = 0.0, LeastCover = 1e9, Covered = 0.0, Skipped = 0.0, SkipFrom = 0.0, Unseen = 0.0;
		int Skips = 0, Gone = 0, Passed = 0, Late = 0;
		std::string Says;
		while (Spent < 3000.0 && !(Rec.bOver && Battle >= Rec.End - 1e-6))
		{
			Spent += Real;
			// (the rules' thread: no further than wanted, no faster than Rate)
			Due = std::min(Due + Real * Rate, 0.5 + Real * Rate);
			const double Want = Battle + (Skip.IsOn() ? Skip.AheadOf(Battle) : 2.5);
			while (!Lines.empty() && Rec.Fought < Want && Due >= 0.5)
			{
				if (!LandFeed::AppendDelta(Lines.front(), Rec, Grown, Error)) { Check(false, Error); return; }
				Lines.pop_front();
				Due -= 0.5;
			}
			if (Lines.empty() && !Rec.bOver) break;
			Book.Read(Rec);
			if (!Skip.IsOn())
			{
				const int Here = Book.Here(Rec, Battle);
				const bool bQuiet = Here < 0 && Battle > 1.0 && Book.IsQuiet(Rec, Battle);
				Quiet = bQuiet ? Quiet + Real : 0.0;
				if (Here >= 0 && !bWatches)
				{
					Book.See(Here, Battle);
					++Gone;
				}
				// (the plate is up after 1.5 s of quiet: FLandBattleState::QuietSaid)
				if (bWatches ? Hands.Step(Real, Quiet > 1.5, ScreenRest::QuietPass::OnLand) : bQuiet)
				{
					Skip.Start(Battle);
					++Skips;
					SkipFrom = Battle;
					Covered = 0.0;
				}
			}
			const double Was = Battle;
			if (Skip.IsOn())
			{
				const LandMoments::Skip::Frame F = Skip.Step(Real, Battle, Rec, Book);
				Battle = F.Battle;
				Covered += Skip.Cover() >= 1.0 ? Real : 0.0;
				if (F.bArrived)
				{
					Skipped += Battle - SkipFrom;
					MostLead = std::max(MostLead, Rec.Fought - Battle);
					LeastCover = std::min(LeastCover, Covered);
					if (F.Which >= 0)
					{
						const LandMoments::Moment& M = Book.All()[static_cast<size_t>(F.Which)];
						if (M.T < Battle + LandMoments::Skip::Before - 0.3 - 1e-6 && Battle - SkipFrom > 1.0) ++Late;
						char Buffer[200];
						std::snprintf(Buffer, sizeof(Buffer), "    %5.1f to %5.1f in %4.1f s: %s\n", SkipFrom, Battle, Covered, LandMoments::Plate(M).c_str());
						Says += Buffer;
					}
				}
				// (nothing goes by under the cover that he was not brought to, and none of his fights there unseen)
				if (Skip.Cover() >= 1.0 && !Skip.IsArriving())
				{
					const LandFeed::View* V = Rec.ViewAt(Battle);
					bool bFights = false;
					for (const LandFeed::Unit& U : V ? V->Units : std::vector<LandFeed::Unit>())
					{
						const LandFeed::Block* B = Rec.BlockOf(U.Id);
						bFights = bFights || (U.Side == Rec.Me && U.Engaged >= 0 && B && B->Kind != "art" && B->Team != "mor");
					}
					Unseen += bFights ? Battle - Was : 0.0;
				}
				for (const LandMoments::Moment& M : Book.All())
				{
					Passed += !bWatches && Skip.Cover() >= 1.0 && !Skip.IsArriving() && M.T > Was && M.T <= Battle && !M.bSeen ? 1 : 0;
				}
			}
			else
			{
				const double To = std::min(Battle + Real * LandMoments::Skip::Plain, Rec.bOver ? Rec.End : Rec.Fought - 1.0);
				Waited += To <= Battle + 1e-9 ? Real : 0.0;
				Battle = std::max(Battle, To);
			}
			Check(Battle >= Was, "the clock never runs back");
		}
		std::printf("%s, the rules at %.0f battle seconds a second: %.0f battle seconds, %.1f real minutes at x1, %.1f %s; %d skips over %.0f battle seconds, %d gone to, the rules %.1f ahead at the most as he comes back\n%s",
			Folder.c_str(), Rate, Battle, Battle * 2.0 / 60.0, Spent / 60.0, bWatches ? "with nothing touched" : "with the key", Skips, Skipped, Gone, MostLead, Says.c_str());
		Check(Rec.bOver, Folder + ": fought to its end");
		Check(bWatches || (Skips > 0 && Gone > 0), Folder + ": quiet stretches passed over and moments gone to");
		Check(Passed == 0, Folder + ": no moment went by under the cover");
		Check(Unseen <= 0.0, Folder + ": none of his units but his guns fought under the cover");
		Check(Late == 0, Folder + ": the picture is back before each moment");
		Check(MostLead <= LandMoments::Skip::Before + 2.6, Folder + ": the rules are not far ahead as he comes back, so his orders land as soon as ever");
		Check(Skips == 0 || LeastCover >= LandMoments::Skip::LeastS - 0.05, Folder + ": the cover stays long enough to read");
		Check(Waited < 2.0, Folder + ": no waiting on the rules after it");
		// (of the quiet it passes over, most of the real time is spared; how much quiet there is differs from battle to battle)
		Check(Spent < Battle * 2.0 - 0.6 * Skipped * 2.0 + 1.0, Folder + ": it saves time");
	}

	void Stopped()
	{
		// (nothing ahead, a key pressed: back at once, where the battle stands; pressed as the cover falls: it lifts)
		LandFeed::Recording Rec = Field();
		LandMoments::Book Book;
		View(Rec, 0.0, { Unit(1, 0) });
		Rec.Fought = 200.0;
		Book.Read(Rec);
		LandMoments::Skip Skip;
		Check(!Skip.IsOn() && Skip.Cover() == 0.0, "off to begin with");
		Skip.Start(10.0);
		double Battle = 10.0, Real = 0.0;
		for (; Real < 2.0; Real += 0.02) Battle = Skip.Step(0.02, Battle, Rec, Book).Battle;
		Check(Skip.Cover() == 1.0 && Battle > 18.0 && Battle < 10.0 + 2.0 * LandMoments::Skip::Fast, "two seconds in: covered, and well on");
		Skip.Stop();
		const LandMoments::Skip::Frame F = Skip.Step(0.02, Battle, Rec, Book);
		Check(F.bArrived && F.Which == -1 && F.Battle - Battle < 0.02, "a key: it ends there, and goes nowhere");
		for (Real = 0.0; Real < LandMoments::Skip::UpS + 0.05; Real += 0.02) Battle = Skip.Step(0.02, Battle, Rec, Book).Battle;
		Check(!Skip.IsOn() && Skip.Cover() == 0.0, "and the cover has lifted");
		Skip.Start(Battle);
		Skip.Step(0.2, Battle, Rec, Book);
		const double Half = Skip.Cover();
		Skip.Stop();
		Skip.Step(0.01, Battle, Rec, Book);
		Check(Half > 0.3 && Half < 0.6 && std::fabs(Skip.Cover() - Half) < 0.1, "stopped as it falls, it lifts from where it had come to");
		// (the rules stop coming: it does not hold him under the cover)
		LandMoments::Skip Stuck;
		Rec.Fought = Battle + 1.0;
		Stuck.Start(Battle);
		for (Real = 0.0; Real < 8.0; Real += 0.02) Battle = Stuck.Step(0.02, Battle, Rec, Book).Battle;
		Check(!Stuck.IsOn(), "rules that stop coming do not hold him under it");
	}

	/** The quick way (the row quickpass), its rules by hand; land_quickpass_test.cpp plays it against the real ones. */
	void Quick()
	{
		constexpr double Frame = 1.0 / 30.0;
		// Goal: what the scout brings, after ScoutBack real seconds (below 0 he never comes). Comes: whether the rules fight on
		// as they are told. Asks: they stop at that battle time with a question to him.
		struct Way { double Took = 0.0, From = 0.0, To = 0.0, PassTo = -1.0; bool bJumped = false, bCouldStop = false, bMapBack = false; int Which = -1; };
		const auto Go = [&](double Goal, double ScoutBack, bool bComes, double Asks, double Key) {
			LandFeed::Recording Rec = Field();
			LandMoments::Book Book;
			for (double T = 0.0; T <= 12.0; T += 1.0) View(Rec, T, { Unit(1, 0) });
			Rec.Fought = 12.5;
			Book.Read(Rec);
			LandMoments::Skip Skip;
			Skip.Start(10.0, true);
			Way Out;
			Out.From = 10.0;
			double Battle = 10.0, Told = 0.0, Map = 10.0;
			for (; Skip.IsOn() && Out.Took < 60.0; Out.Took += Frame)
			{
				if (Skip.WantsScout() && ScoutBack >= 0.0 && Out.Took >= ScoutBack) Skip.Goal(Goal);
				if (Key > 0.0 && Out.Took >= Key && Out.Took < Key + Frame)
				{
					Out.bCouldStop = Skip.CanStop();
					Skip.Stop();
				}
				const LandMoments::Skip::Frame F = Skip.Step(Frame, Battle, Rec, Book);
				if (F.PassTo >= 0.0) Out.PassTo = Told = F.PassTo;
				Out.bJumped = Out.bJumped || F.bJumped;
				if (F.bArrived) Out.Which = F.Which;
				Battle = F.Battle;
				Out.bMapBack = Out.bMapBack || Skip.MapAt(Battle) < Map - 1e-6;
				Map = Skip.MapAt(Battle);
				// (the rules: sixty battle seconds a real one unseen, five with the men drawn)
				const double Want = std::max(Told, Battle + Skip.AheadOf(Battle));
				if (bComes || Told <= 0.0) Rec.Fought = std::max(Rec.Fought, std::min(Want, Rec.Fought + Frame * (Rec.Fought < Told ? 60.0 : 5.0)));
				if (Asks > 0.0 && Rec.Fought >= Asks)
				{
					Rec.Fought = Asks;
					Rec.After = 1;
				}
				while (Rec.Views.back().T + 1.0 <= Rec.Fought) View(Rec, Rec.Views.back().T + 1.0, { Rec.Views.back().T + 1.0 >= 100.0 ? Unit(1, 0, "steady", 11) : Unit(1, 0) });
				Book.Read(Rec);
			}
			Out.To = Battle;
			return Out;
		};
		const Way All = Go(100.0, 0.3, true, 0.0, 0.0);
		Check(All.bJumped && All.Which >= 0 && All.Took > 3.5 && All.Took < 5.0, "ninety battle seconds in four to five real ones");
		Check(std::fabs(All.PassTo - (100.0 - LandMoments::Skip::Before - LandMoments::Skip::Settle)) < 1e-9 && All.To < 100.0, "the men are drawn again a little before it, and he is back before it");
		Check(!All.bMapBack, "the map's clock never runs back");
		const Way Late = Go(100.0, 0.3, true, 0.0, 1.0);
		Check(!Late.bCouldStop && Late.Which >= 0 && std::fabs(Late.To - All.To) < 0.7, "a key once the rules are on their way: it goes there all the same");
		const Way Early = Go(100.0, 2.0, true, 0.0, 1.0);
		Check(Early.bCouldStop && !Early.bJumped && Early.PassTo < 0.0 && Early.Which == -1 && Early.To < 11.5, "a key while the scout is out: back where the battle stands");
		const Way Near = Go(18.0, 0.3, true, 0.0, 0.0);
		Check(Near.PassTo < 0.0 && !Near.bJumped && Near.Took < 60.0, "a moment close by: run fast, as without the quick way");
		const Way None = Go(100.0, -1.0, true, 0.0, 0.0);
		Check(None.PassTo < 0.0 && !None.bJumped && None.Which >= 0 && None.Took < 60.0, "a scout who never comes: run fast after a while, to the same moment");
		const Way Asked = Go(90.0, 0.3, true, 90.0, 0.0);
		Check(Asked.bJumped && Asked.Took < 5.0 && Asked.To < 90.0, "a question put to him on the way: he is brought to it without a wait");
		const Way Dead = Go(100.0, 0.3, false, 0.0, 0.0);
		Check(Dead.Took > LandMoments::Skip::RulesS && Dead.Took < LandMoments::Skip::RulesS + 3.0 && Dead.To < 14.0, "rules that never come do not hold him under the map");
	}
}

/** ALL QUIET is no word while the guns fire (the land testers, 26 December 2026). */
void Guns()
{
	LandFeed::Recording Rec = Field();
	View(Rec, 10.0, { Unit(1, 0), Unit(3, 0), Unit(11, 1), Unit(12, 1) });
	Check(!LandMoments::Book::OnlyGuns(Rec, 10.5), "nobody fires");
	View(Rec, 11.0, { Unit(1, 0, "steady", 11), Unit(3, 0), Unit(11, 1), Unit(12, 1) });
	Check(!LandMoments::Book::OnlyGuns(Rec, 11.5), "the infantry alone");
	View(Rec, 12.0, { Unit(1, 0), Unit(3, 0, "steady", 11), Unit(11, 1), Unit(12, 1) });
	Check(!LandMoments::Book::OnlyGuns(Rec, 11.5) && LandMoments::Book::OnlyGuns(Rec, 12.5), "his artillery, from when it fires on");
	View(Rec, 13.0, { Unit(1, 0), Unit(3, 0), Unit(11, 1), Unit(12, 1) });
	Check(LandMoments::Book::OnlyGuns(Rec, 13.5), "between two salvos as well");
	Check(!LandMoments::Book::OnlyGuns(Rec, 60.0), "not long after");
}

int main(int Argc, char** Argv)
{
	ByHand();
	Guns();
	Stopped();
	Quick();
	for (int K = 1; K < Argc; ++K)
	{
		Play(Argv[K], 20.0);
		Play(Argv[K], 5.0);
		Play(Argv[K], 20.0, true);
	}
	std::printf("%s: %d checks, %d failed\n", Failed == 0 ? "OK" : "FAILED", Held, Failed);
	return Failed == 0 ? 0 : 1;
}
