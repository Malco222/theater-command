// The plainer battle screen's words' cloud test (release 2, row clearhud; Brian, 24 December 2026: "making sure the
// gameplay during the battles is easy and fun"). Battle/LandHudWords is plain C++, so what the screen relies on is held
// here:
//  - the aim: an attacker breaks the enemy, a defender holds, the time is the day's less the clock, whole before the
//    battle begins, marked in its last minute; a broken army, an army falling back and a battle over say so or nothing;
//  - the dispatches: several of one kind and side within five seconds are one line with their number, one alone keeps the
//    rules' own words, the two sides are never told together, a line is gone nine seconds after its last, and where there
//    are too many the small news goes first; none stays up that its unit has outlived, and no words stand there twice;
//  - an army worn out with most of it still steady is spent, never "broken";
//  - every button the screen draws in a battle has its sentence, and a unit's card, which has a plate of its own, none.
//  - the day in numbers on the after card: the losses are the rules' own, a unit's harm is its share of what the blocks it
//    struck lost, every unit of his has its word, and a tip comes only after a day lost or narrowly won, from what happened.
// Usage: land_hud_words_test <LandBattleScreen.cpp>

#include "Battle/LandHudWords.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>

namespace
{
	int Failures = 0;

	void Check(bool bOk, const std::string& What)
	{
		if (bOk) return;
		++Failures;
		std::printf("FAIL: %s\n", What.c_str());
	}

	void Same(const std::string& Got, const std::string& Want, const std::string& What)
	{
		Check(Got == Want, What + ": \"" + Got + "\", not \"" + Want + "\"");
	}

	LandFeed::Recording Live(int Me)
	{
		LandFeed::Recording Rec;
		Rec.bLive = true;
		Rec.Me = Me;
		Rec.Limit = 360.0;
		return Rec;
	}

	void Tell(LandFeed::Recording& Rec, double T, const char* What, const char* Side, int Unit, const char* Text)
	{
		LandFeed::Event E;
		E.T = T;
		E.What = What;
		E.Side = Side;
		E.Unit = Unit;
		E.Text = Text;
		Rec.Events.push_back(E);
	}
}

int main(int Count, char** Words)
{
	const std::string Dot = "  \xC2\xB7  ";
	// ---- The aim ----
	{
		LandFeed::Recording Rec = Live(0);
		Same(LandHudWords::AimAt(Rec, 100.0, false).Line(), "BREAK THEIR ARMY" + Dot + "4:20 LEFT", "an attack");
		Check(!LandHudWords::AimAt(Rec, 299.0, false).bLast && LandHudWords::AimAt(Rec, 300.0, false).bLast, "the last minute");
		Same(LandHudWords::AimAt(Rec, 400.0, false).Line(), "BREAK THEIR ARMY" + Dot + "0:00 LEFT", "past the day's end");
		Same(LandHudWords::AimAt(Rec, 100.0, true).Line(), "YOUR ARMY IS FALLING BACK", "all fall back");
		Rec.bSetup = true;
		Same(LandHudWords::AimAt(Rec, 0.0, false).Line(), "BREAK THEIR ARMY" + Dot + "IN 6:00", "an attack set out");
		Rec.bSetup = false;
		Rec.After = 1;
		Rec.AfterAt = 90.0;
		Rec.AfterWinner = 0;
		Same(LandHudWords::AimAt(Rec, 89.0, false).Line(), "BREAK THEIR ARMY" + Dot + "4:31 LEFT", "before the break");
		Same(LandHudWords::AimAt(Rec, 90.0, false).Line(), "THEIR ARMY HAS BROKEN", "their break");
		Rec.AfterWinner = 1;
		Same(LandHudWords::AimAt(Rec, 90.0, false).Line(), "YOUR ARMY HAS BROKEN", "his break");
		// (worn out with most of it still steady: spent, in the aim's line and in the question's heading, on either side)
		struct Gone { int Broke; const char* Reason; int Me; const char* Says; const char* Head; };
		for (const Gone& Each : { Gone{ 1, "worn", 0, "THEIR ARMY GIVES UP THE GROUND", "The Soviet army gives up the ground." }, Gone{ 0, "worn", 1, "THEIR ATTACK IS CALLED OFF", "The Soviet army calls off its attack." },
			Gone{ 1, "worn", 1, "YOUR ARMY GIVES UP THE GROUND", "The Soviet army gives up the ground." }, Gone{ 0, "worn", 0, "YOUR ATTACK CAN'T GO ON", "The Soviet army calls off its attack." },
			Gone{ 1, "running", 0, "THEIR ARMY HAS BROKEN", "The Soviet army has broken." }, Gone{ 0, "", 1, "THEIR ARMY HAS BROKEN", "The Soviet army has broken." } })
		{
			LandFeed::Recording Day = Live(Each.Me);
			Tell(Day, 80.0, "broken", Each.Broke == 0 ? "def" : "att", -1, "The other army, never asked about.");
			Tell(Day, 90.0, "broken", Each.Broke == 0 ? "att" : "def", -1, "Its reason.");
			Day.Events.front().Broke = "running";
			Day.Events.back().Broke = Each.Reason;
			Day.After = 1;
			Day.AfterAt = 90.0;
			Day.AfterBroke = Each.Broke;
			Day.AfterWinner = 1 - Each.Broke;
			Day.AfterBrokeName = "The Soviet army";
			Same(LandHudWords::AimAt(Day, 90.0, false).Line(), Each.Says, "how it gave way");
			Same(LandHudWords::BreakHead(Day), Each.Head, "the question's heading");
		}
		// (the end: told when the battle shown gets there, not when the rules, a few seconds ahead of it, know it)
		Rec.bOver = true;
		Rec.End = 120.0;
		Rec.Result.Winner = "def";
		Rec.Result.How = "rout";
		Same(LandHudWords::AimAt(Rec, 119.0, false).Line(), "YOUR ARMY HAS BROKEN", "the end known to the rules alone");
		Rec.After = 0;
		Same(LandHudWords::AimAt(Rec, 119.0, false).Line(), "BREAK THEIR ARMY" + Dot + "4:01 LEFT", "the same with no pursuit");
		struct Ended { int Me; const char* Winner; const char* How; const char* Says; };
		for (const Ended& Each : { Ended{ 0, "def", "rout", "YOUR ARMY HAS BROKEN" }, Ended{ 0, "att", "destroyed", "THEIR ARMY HAS BROKEN" }, Ended{ 0, "def", "spent", "YOUR ATTACK CAN'T GO ON" },
			Ended{ 1, "def", "spent", "THEIR ATTACK IS CALLED OFF" }, Ended{ 0, "att", "spent", "THEIR ARMY GIVES UP THE GROUND" }, Ended{ 1, "att", "spent", "YOUR ARMY GIVES UP THE GROUND" },
			Ended{ 0, "def", "withdrew", "YOUR ARMY HAS WITHDRAWN" }, Ended{ 0, "att", "withdrew", "THEIR ARMY HAS WITHDRAWN" }, Ended{ 0, "att", "time", "THE DAY IS OVER" }, Ended{ 1, "att", "time", "THE DAY IS OVER" },
			Ended{ 0, "att", "objective", "THE BATTLE IS DECIDED" } })
		{
			LandFeed::Recording Done = Live(Each.Me);
			Done.bOver = true;
			Done.End = 120.0;
			Done.Result.Winner = Each.Winner;
			Done.Result.How = Each.How;
			const bool bHis = LandFeed::SideOf(Each.Winner) == Each.Me;
			const LandHudWords::Aim Last = LandHudWords::AimAt(Done, 120.0, true);
			Same(Last.Line(), std::string(Each.Says) + Dot + (bHis ? "THE FIELD IS YOURS" : "THE FIELD IS THEIRS"), "the end");
			Check(Last.Won == (bHis ? 1 : -1) && !Last.bLast, "who holds the field");
		}
		Rec.Result.Winner.clear();
		Same(LandHudWords::AimAt(Rec, 120.0, false).Line(), "", "an end that names nobody");
		LandFeed::Recording Def = Live(1);
		Same(LandHudWords::AimAt(Def, 8.0, false).Line(), "HOLD YOUR GROUND" + Dot + "5:52 LEFT", "a defence");
		Def.bSetup = true;
		Same(LandHudWords::AimAt(Def, 0.0, false).Line(), "HOLD YOUR GROUND" + Dot + "FOR 6:00", "a defence set out");
		Def.bLive = false;
		Same(LandHudWords::AimAt(Def, 0.0, false).Line(), "", "a film has no aim");
	}
	// ---- An enemy called the same as one of his own has its nation before its name ----
	{
		LandFeed::Recording Rec = Live(0);
		Rec.Sides[0].Nat = "HUN";
		Rec.Sides[1].Nat = "ROM";
		Rec.Sides[1].Adj = "Romanian";
		const auto Add = [&Rec](int Id, int Side, const char* Nat, const char* Short)
		{
			LandFeed::Block B;
			B.Id = Id;
			B.Side = Side;
			B.Nat = Nat;
			B.Short = Short;
			Rec.Blocks.push_back(B);
		};
		Rec.Blocks.clear();
		Add(1, 0, "HUN", "1st Infantry Regiment");
		Add(2, 1, "ROM", "1st Infantry Regiment");
		Add(3, 1, "ROM", "2nd Infantry Regiment");
		Add(4, 1, "GER", "1st Infantry Regiment");
		Same(Rec.CallOf(2), "Romanian 1st Infantry Regiment", "the enemy's 1st");
		Same(Rec.CallOf(1), "1st Infantry Regiment", "his own");
		Same(Rec.CallOf(3), "2nd Infantry Regiment", "one he has none of");
		Same(Rec.CallOf(4), "enemy 1st Infantry Regiment", "one of another country beside them");
		Same(Rec.CallOf(9), "", "nobody");
	}
	// ---- An army near breaking says so for as long as it is (the land testers, 26 December 2026) ----
	{
		const LandFeed::Recording Rec = Live(0);
		const std::string Left = Dot + "4:20 LEFT";
		Same(LandHudWords::AimAt(Rec, 100.0, false, 0.74, 0.74).Line(), "BREAK THEIR ARMY" + Left, "neither near it");
		const LandHudWords::Aim His = LandHudWords::AimAt(Rec, 100.0, false, 0.75, 0.2), Theirs = LandHudWords::AimAt(Rec, 100.0, false, 0.2, 0.9);
		Same(His.Line(), "YOUR ARMY IS NEAR BREAKING" + Left, "his army near breaking");
		Same(Theirs.Line(), "THEIR ARMY IS NEAR BREAKING" + Left, "theirs");
		Check(His.bNear && !Theirs.bNear, "amber for his alone");
		Check(His.IsUrgent() && Theirs.IsUrgent() && !LandHudWords::AimAt(Rec, 100.0, false, 0.74, 0.74).IsUrgent() && LandHudWords::AimAt(Rec, 310.0, false).IsUrgent(), "what must be seen, and the last minute");
		{
			// (and why, as the rules' warning has it)
			LandFeed::Recording Told = Rec;
			Tell(Told, 90.0, "nearBreak", "att", -1, "Your army is near breaking.");
			Same(LandHudWords::AimAt(Told, 100.0, false, 0.75, 0.2).Line(), "YOUR ARMY IS NEAR BREAKING" + Left, "no reason given");
			Told.Events.back().Nearer = "worn";
			Same(LandHudWords::AimAt(Told, 100.0, false, 0.75, 0.2).Line(), "HEAVY LOSSES: YOUR ARMY IS NEAR BREAKING" + Left, "of its losses");
			Told.Events.back().Nearer = "running";
			Same(LandHudWords::AimAt(Told, 100.0, false, 0.75, 0.2).Line(), "UNITS RUNNING: YOUR ARMY IS NEAR BREAKING" + Left, "of those that run");
			Told.Events.back().Nearer = "early";
			Same(LandHudWords::AimAt(Told, 100.0, false, 0.75, 0.2).Line(), "YOUR ARMY IS NEAR BREAKING" + Left, "no heavy losses where there are hardly any");
			// (and from when it comes apart, that, whatever its bar)
			Tell(Told, 95.0, "land:cracks", "att", -1, "Your army is cracking: its units give way one after another.");
			const LandHudWords::Aim Apart = LandHudWords::AimAt(Told, 96.0, false, 0.99, 0.2);
			Same(Apart.Line(), "YOUR ARMY IS COMING APART" + (Dot + "4:24 LEFT"), "his army comes apart");
			Check(Apart.bNear && Apart.IsUrgent(), "in amber, and it must be seen");
			Check(LandHudWords::ComingApart(Told, 95.0) && !LandHudWords::ComingApart(Told, 94.9), "ALL FALL BACK is taken from then on no more");
			Same(LandHudWords::AimAt(Told, 94.0, false, 0.99, 0.2).Line(), "YOUR ARMY IS NEAR BREAKING" + (Dot + "4:26 LEFT"), "not before it does");
			// (the rules know of the break before his picture shows it: the button must not come back in between)
			Told.After = 1;
			Told.AfterAt = 100.0;
			Check(LandHudWords::ComingApart(Told, 99.0) && !LandHudWords::ComingApart(Told, 100.0), "it is coming apart until his picture shows the break");
			Told.After = 0;
			Told.AfterAt = 0.0;
			Told.Events.back().Side = "def";
			const LandHudWords::Aim Foe = LandHudWords::AimAt(Told, 96.0, false, 0.8, 0.95);
			Same(Foe.Line(), "THEIR ARMY IS COMING APART" + (Dot + "4:24 LEFT"), "theirs does");
			Check(!Foe.bNear && Foe.IsUrgent(), "not amber");
			Check(!LandHudWords::ComingApart(Told, 96.0), "his own army may still fall back whole");
		}
		Same(LandHudWords::AimAt(Rec, 100.0, false, 0.8, 0.9).Line(), "BOTH ARMIES ARE NEAR BREAKING" + Left, "both");
		Same(LandHudWords::AimAt(Rec, 100.0, true, 0.8, 0.9).Line(), "YOUR ARMY IS FALLING BACK", "an army that falls back says that");
	}
	// ---- The strip's rows go to the news that matters ----
	{
		LandFeed::Recording Rec = Live(0);
		Tell(Rec, 10.0, "routing", "att", 1, "1 breaks and runs.");
		for (int K = 0; K < 8; ++K) Tell(Rec, 11.0 + 0.5 * K, K % 2 ? "contact" : "land:cut", K < 4 ? "att" : "def", 20 + K, ("news " + std::to_string(K)).c_str());
		Tell(Rec, 16.0, "nearBreak", "att", 0, "Your army is near breaking.");
		for (int K = 0; K < 4; ++K) Tell(Rec, 17.0 + 0.2 * K, "land:wire", "att", 30 + K, "A telephone line is cut.");
		const std::vector<LandDesk::Line> All = LandHudWords::Gather(Rec, 18.0, 6), Few = LandHudWords::Gather(Rec, 18.0, 2);
		Check(Few.size() == 2 && Few[0].Text == "1 breaks and runs." && Few[1].Text == "Your army is near breaking.", "with room for two, the two that matter");
		const std::vector<LandDesk::Line> Up = LandHudWords::Fit(All, std::vector<int>(All.size(), 1), 3);
		bool bRuns = false, bNear = false;
		for (const LandDesk::Line& L : Up)
		{
			bRuns = bRuns || L.Text == "1 breaks and runs.";
			bNear = bNear || L.Text == "Your army is near breaking.";
		}
		Check(Up.size() == 3 && bRuns && bNear, "three rows: both of them, and one more");
		for (size_t K = 1; K < Up.size(); ++K) Check(Up[K - 1].T <= Up[K].T, "oldest first, as before");
		const std::vector<LandDesk::Line> Tall = LandHudWords::Fit(All, std::vector<int>(All.size(), 2), 3);
		Check(Tall.size() == 1 && Tall[0].Text == "Your army is near breaking.", "one of two rows leaves no room for another");
		Check(LandHudWords::Fit(All, std::vector<int>(All.size(), 5), 3).size() == 1, "the first has its place however long it is");
		Check(LandHudWords::Fit({}, {}, 3).empty(), "nothing of nothing");
	}
	// ---- The dispatches ----
	{
		LandFeed::Recording Rec = Live(0);
		Tell(Rec, 10.0, "contact", "att", 3, "3 is in action.");
		Tell(Rec, 11.0, "contact", "def", 7, "7 is in action.");
		Tell(Rec, 12.0, "contact", "att", 4, "4 is in action.");
		Tell(Rec, 14.0, "contact", "att", 4, "4 is in action.");
		Tell(Rec, 15.5, "contact", "att", 5, "5 is in action.");
		Tell(Rec, 16.0, "land:bearers", "att", 5, "5 carries back its wounded.");
		Tell(Rec, 16.5, "routing", "att", 4, "4 breaks and runs.");
		const std::vector<LandDesk::Line> At12 = LandHudWords::Gather(Rec, 12.0, 6);
		Check(At12.size() == 2, "two lines at 12 s");
		if (At12.size() == 2)
		{
			Same(At12[0].Text, "7 is in action.", "one alone keeps the rules' words");
			Same(At12[1].Text, "2 of your units are in action.", "two of his told as one");
			Check(At12[0].Side == 1 && At12[1].Side == 0, "the sides kept apart");
		}
		const std::vector<LandDesk::Line> At17 = LandHudWords::Gather(Rec, 17.0, 6);
		Check(At17.size() == 5, "five lines at 17 s");
		Check(!At17.empty() && At17.back().Text == "4 breaks and runs.", "the newest last");
		const std::vector<LandDesk::Line> Few = LandHudWords::Gather(Rec, 17.0, 3);
		Check(Few.size() == 3, "three at the most");
		for (const LandDesk::Line& L : Few) Check(L.Text.find("wounded") == std::string::npos, "the small news goes first");
		Check(LandHudWords::Gather(Rec, 9.9, 6).empty(), "nothing before it happens");
		Check(LandHudWords::Gather(Rec, 26.0, 6).empty(), "nothing nine seconds after the last");
	}
	// ---- The dispatches a unit has outlived, and the same words twice (the MacBook Air's pictures of 25 December): on the
	// plainer screen and on the desk both screens share. ----
	{
		LandFeed::Recording Rec = Live(0);
		Rec.End = 360.0;
		auto Look = [&Rec](double T, const char* Third, const char* Fourth)
		{
			LandFeed::View V;
			V.T = T;
			V.Units.resize(2);
			V.Units[0].Id = 3;
			V.Units[0].Act = Third;
			V.Units[1].Id = 4;
			V.Units[1].Act = Fourth;
			Rec.Views.push_back(V);
		};
		Look(9.0, "idle", "idle");
		Look(13.0, "march", "idle");
		Look(15.0, "march", "fight");
		Tell(Rec, 10.0, "land:hidden", "att", 3, "3 is out of the enemy's sight in the woods.");
		Tell(Rec, 11.0, "land:hidden", "att", 4, "4 is out of the enemy's sight in the woods.");
		LandDesk::Desk Desk;
		Desk.Begin(Rec, 0);
		auto Up = [&](double T, const char* Plain, const char* Older)
		{
			std::string One, Two;
			for (const LandDesk::Line& L : LandHudWords::Gather(Rec, T, 6)) One += L.Text + "|";
			for (const LandDesk::Line& L : Desk.Update(T, 0.1).Lines) Two += L.Text + "|";
			Same(One, Plain, "the plainer screen's messages");
			Same(Two, Older, "the desk's messages");
		};
		Up(12.0, "2 of your units are out of the enemy's sight.|", "3 is out of the enemy's sight in the woods.|4 is out of the enemy's sight in the woods.|");
		Up(14.0, "4 is out of the enemy's sight in the woods.|", "4 is out of the enemy's sight in the woods.|");
		Up(15.0, "", "");
		Tell(Rec, 30.0, "land:cut", "att", 3, "3 cuts a gap through the hedge.");
		Tell(Rec, 33.0, "contact", "att", 4, "4 is in action.");
		Tell(Rec, 36.0, "land:cut", "att", 3, "3 cuts a gap through the hedge.");
		Up(34.0, "3 cuts a gap through the hedge.|4 is in action.|", "3 cuts a gap through the hedge.|4 is in action.|");
		Up(37.0, "4 is in action.|3 cuts a gap through the hedge.|", "4 is in action.|3 cuts a gap through the hedge.|");
	}
	// ---- The buttons: every action word the screen names in its own source has its sentence, but for those that need
	// none (a unit's card and a drawn shape have plates of their own; a question's buttons stand under its own words). ----
	{
		const std::set<std::string> Quiet = { "general:pursue", "map:look" };
		std::ifstream In(Count > 1 ? Words[1] : "");
		std::stringstream Whole;
		Whole << In.rdbuf();
		const std::string Source = Whole.str();
		Check(!Source.empty(), "the screen's source is read");
		const std::regex Named("TEXT\\(\"((?:general|map|speed):[a-z0-9]+)\"\\)");
		std::set<std::string> Seen;
		for (std::sregex_iterator It(Source.begin(), Source.end(), Named), End; It != End; ++It) Seen.insert((*It)[1]);
		Check(Seen.size() > 12, "the screen names its buttons");
		for (const std::string& One : Seen)
		{
			if (!Quiet.count(One)) Check(!LandHudWords::HintOf(One).empty(), "no sentence for " + One);
		}
		Check(!LandHudWords::HintOf("general:view:2").empty(), "a kept view has its sentence");
		Check(LandHudWords::HintOf("pick:3").empty(), "a card has none");
	}
	// ---- What the thing under the pointer is for: told once the pointer rests on it, long enough to read, then gone. ----
	{
		Check(LandHudWords::HintShown(0.1, 80) <= 0.0, "nothing while the pointer passes over");
		for (const size_t Letters : { 4u, 80u, 258u })
		{
			Check(LandHudWords::HintShown(0.3, Letters) >= 1.0, "there as soon as it rests");
			Check(LandHudWords::HintShown(std::max(3.5, static_cast<double>(Letters) / 12.0), Letters) >= 1.0, "a slow reader reads it to its end");
			Check(LandHudWords::HintShown(33.0, Letters) <= 0.0 && LandHudWords::HintShown(1.0e9, Letters) <= 0.0, "and none stays under a mouse that lies still");
			double Was = 1.0, Drop = 0.0;
			for (double T = 0.3; T < 40.0; T += 1.0 / 60.0)
			{
				const double Is = LandHudWords::HintShown(T, Letters);
				Check(Is <= Was && Is >= 0.0, "it only fades");
				Drop = std::max(Drop, Was - Is);
				Was = Is;
			}
			Check(Drop < 0.05, "and never at a stroke");
		}
	}
	// ---- The day in numbers ----
	{
		LandFeed::Recording Rec = Live(1);
		auto Add = [&Rec](int Id, int Side, const char* Kind, const char* Short, int Men, int Afv, double Str, const char* State)
		{
			LandFeed::Block B;
			B.Id = Id;
			B.Side = Side;
			B.Kind = Kind;
			B.Short = Short;
			B.Name = std::string(Short) + " Division";
			B.Men0 = Men;
			B.Afv = Afv;
			Rec.Blocks.push_back(B);
			if (Rec.Views.empty()) Rec.Views.push_back({});
			LandFeed::Unit U;
			U.Id = Id;
			U.Side = Side;
			U.Str = Str;
			U.State = State;
			U.bTaken = Side == Rec.Me; // (he has led every one of them)
			Rec.Views.back().Units.push_back(U);
		};
		auto Fire = [&Rec](int By, int On, LandFeed::Result R, int Times)
		{
			for (int K = 0; K < Times; ++K)
			{
				LandFeed::Round Shot;
				Shot.By = By;
				Shot.On = On;
				Shot.R = R;
				Rec.Rounds.push_back(Shot);
			}
		};
		Add(1, 0, "inf", "1st Infantry", 10000, 0, 0.6, "steady");
		Add(2, 0, "arm", "2nd Armored", 10000, 200, 0.5, "routing");
		Add(11, 1, "inf", "11th Infantry", 12000, 0, 0.7, "steady");
		Add(12, 1, "arm", "12th Panzer", 12000, 100, 0.9, "steady");
		Add(13, 1, "inf", "13th Infantry", 12000, 0, 0.8, "routing");
		Add(14, 1, "art", "14th Artillery", 12000, 0, 0.95, "steady");
		Check(!LandHudWords::DayOf(Rec).bShow, "no day before the battle is over");
		Rec.bOver = true;
		Rec.Result.Winner = "att";
		Rec.Result.How = "rout";
		Rec.Result.Level = "Close victory";
		Rec.Result.MenAtt = 9100;
		Rec.Result.MenDef = 7800;
		Fire(11, 1, LandFeed::Result::Kill, 3);
		Fire(12, 1, LandFeed::Result::Kill, 1);
		Fire(12, 2, LandFeed::Result::Kill, 2);
		Fire(13, 1, LandFeed::Result::Miss, 40);
		Fire(1, 11, LandFeed::Result::Kill, 5);
		Fire(-1, 11, LandFeed::Result::Kill, 5);
		const LandHudWords::Day Day = LandHudWords::DayOf(Rec);
		Check(Day.bShow && Day.MenLost[0] == 7800 && Day.MenLost[1] == 9100 && Day.Men[0] == 48000 && Day.Men[1] == 20000, "the men, his side's first");
		Check(Day.TanksLost[0] == 10 && Day.Tanks[0] == 100 && Day.TanksLost[1] == 100 && Day.Tanks[1] == 200, "the tanks, his side's first");
		Check(Day.Units.size() == 4, "every unit of his, none of theirs");
		if (Day.Units.size() == 4)
		{
			Same(Day.Units[0].Word, "HARDEST HIT", "the hardest hit");
			Same(Day.Units[1].Word, "FELL BACK", "a steady one of an army that lost the field");
			Same(Day.Units[2].Word, "FLED", "one that ran");
			Same(Day.Units[3].Word, "NEVER FIRED", "one that never fired");
			Check(!Day.Units[0].bBest && Day.Units[1].bBest && !Day.Units[1].bMarked && Day.Units[3].bMarked, "who is marked");
		}
		// (11th: 3 of the 4 that fell of the 1st's 4,000 lost, 3,000; 12th: the other 1,000 and all 5,000 of the 2nd's)
		Same(Day.Best, "12th Panzer Division did the most: more than half of the harm your army did.", "who did the most");
		Same(Day.Tip, "14th Artillery Division never fired a shot. Bring every unit near enough to fight.", "the tip");
		Rec.Blocks.back().bJoins = true;
		Same(LandHudWords::DayOf(Rec).Units.back().Word, "CAME TOO LATE", "one from next door that came too late");
		Same(LandHudWords::DayOf(Rec).Tip, "", "which is no fault of his");
		Rec.Blocks.back().bJoins = false;
		Fire(14, 1, LandFeed::Result::Miss, 1);
		Same(LandHudWords::DayOf(Rec).Tip, "", "nothing to say");
		// (hit from the side: units, not times, at least two and a third of them, and only while both armies fought)
		const std::string Flank = " were hit from the side or from behind, where a hit does up to twice the harm. Keep them side by side, facing the enemy.";
		for (int K = 0; K < 9; ++K) Tell(Rec, 1.0 * K, "flanked", "def", 11, "11th Infantry Division is hit from the flank.");
		Tell(Rec, 40.0, "flanked", "att", 1, "1st Infantry Division is hit from the flank.");
		Same(LandHudWords::DayOf(Rec).Tip, "", "one unit nine times is one unit");
		Tell(Rec, 50.0, "flanked", "def", 12, "12th Panzer Division is hit from the flank.");
		Same(LandHudWords::DayOf(Rec).Tip, "2 of the 4 units you led" + Flank, "hit from the side");
		Rec.After = 1;
		Rec.AfterAt = 45.0;
		Same(LandHudWords::DayOf(Rec).Tip, "", "not those hit as the army ran");
		Rec.After = 0;
		{
			LandFeed::Recording All = Rec;
			Tell(All, 51.0, "flanked", "def", 13, "13th Infantry Division is hit from the flank.");
			Tell(All, 52.0, "flanked", "def", 14, "14th Artillery Division is hit from the flank.");
			Same(LandHudWords::DayOf(All).Tip, "All the units you led" + Flank, "every one of them");
			// (none of it his doing: he is told how to lead, not what his staff did wrong)
			for (LandFeed::Unit& U : All.Views.back().Units) U.bTaken = U.Id == 13;
			Same(LandHudWords::DayOf(All).Tip, "", "one led and hit, three that the staff led");
			for (LandFeed::Unit& U : All.Views.back().Units) U.bTaken = false;
			Same(LandHudWords::DayOf(All).Tip, "Your staff led every unit today. Click one of your units, then right-click where it should go, to lead it yourself.", "a day he only watched");
			All.Result.Winner = "def";
			All.Result.Level = "Decisive defeat";
			Same(LandHudWords::DayOf(All).Tip, "", "and won: nothing to say");
			// (a defense well won in the attack's words is a close thing: A VICTORY got a lesson all the same)
			All.Result.Level = "Close defeat";
			All.Result.MenAtt = 18000;
			Same(LandHudWords::Verdict("Close victory", LandHudWords::DayOf(All)), "A VICTORY", "the stamp of a defense won two to one");
			Same(LandHudWords::DayOf(All).Tip, "", "needs no lesson either");
		}
		// (what is left of a unit is part of its word: a fifth of its men left is not STEADY)
		{
			LandFeed::Recording Bled = Rec;
			for (LandFeed::Unit& U : Bled.Views.back().Units)
			{
				if (U.Id == 11) U.Str = 0.21;
				if (U.Id == 12) U.Str = 0.45;
				if (U.Id == 14) U.Str = 0.6;
			}
			LandHudWords::Day Of = LandHudWords::DayOf(Bled);
			Same(Of.Units[0].Word, "ALMOST GONE", "a fifth left");
			Same(Of.Units[1].Word, "HARD HIT", "under a half left");
			Same(Of.Units[3].Word, "FELL BACK", "the worst is told already");
			Check(Of.Units[0].bMarked && Of.Units[1].bMarked && !Of.Units[3].bMarked, "and marked");
			// (the field held: they stood)
			Bled.Result.Winner = "def";
			for (LandFeed::Unit& U : Bled.Views.back().Units)
			{
				if (U.Id == 11 || U.Id == 12) U.Str = 0.9;
			}
			Of = LandHudWords::DayOf(Bled);
			Same(Of.Units[0].Word, "STEADY", "a steady unit of an army that won");
			Same(Of.Units[3].Word, "HARDEST HIT", "the worst of them");
			Bled.Result.Winner = "att";
			Bled.Result.How = "objective";
			Same(LandHudWords::DayOf(Bled).Units[0].Word, "STEADY", "a day the staff fought out: nobody was seen to leave");
		}
		// (a corps that came worn: its word and its mark are of what it lost here, not of what it lacked when it came)
		{
			LandFeed::Recording Worn = Rec;
			Worn.Result.Winner = "def";
			for (LandFeed::Unit& U : Worn.Views.back().Units)
			{
				if (U.Id == 11) { U.Str = 0.11; U.Men = 12000; }
				if (U.Id == 12) { U.Str = 0.72; U.Men = 9600; }
				if (U.Id == 14) { U.Str = 0.6; U.Men = 7200; }
			}
			const LandHudWords::Day Of = LandHudWords::DayOf(Worn);
			Same(Of.Units[0].Word, "STEADY", "come with a ninth of its strength, and not a man lost");
			Check(!Of.Units[0].bMarked && std::abs(Of.Units[0].Came - 0.11) < 1e-9 && std::abs(Of.Units[0].Left - 0.11) < 1e-9, "its bar shows how it came");
			Check(std::abs(Of.Units[1].Came - 0.9) < 1e-9, "come at nine tenths, a fifth of that lost here");
			Same(Of.Units[3].Word, "HARDEST HIT", "the one that lost the most here");
			Check(Of.Units[3].Came == 1.0, "come whole");
		}
		// ---- The result's stamp: NARROW only where the losses on the card say so. ----
		{
			LandHudWords::Day Of;
			Of.bShow = true;
			auto Lost = [&Of](int His, int Theirs) { Of.MenLost[0] = His; Of.MenLost[1] = Theirs; };
			Lost(9100, 7800);
			Same(LandHudWords::Verdict("Close victory", Of), "A NARROW VICTORY", "a narrow one");
			Lost(3300, 24500);
			Same(LandHudWords::Verdict("Close victory", Of), "A VICTORY", "3,300 men against 24,500");
			Same(LandHudWords::Verdict("Close defeat", Of), "A NARROW DEFEAT", "lost, and the enemy the worse for it");
			Lost(24500, 3300);
			Same(LandHudWords::Verdict("Close defeat", Of), "A DEFEAT", "no narrow defeat");
			Same(LandHudWords::Verdict("Close victory", Of), "A NARROW VICTORY", "won, at a price");
			Same(LandHudWords::Verdict("Decisive victory", Of), "A DECISIVE VICTORY", "the others as they are");
			{
				LandHudWords::Day Algiers = Of;
				Algiers.Men[0] = 165000; Algiers.Men[1] = 105000; Algiers.MenLost[0] = 7200; Algiers.MenLost[1] = 13400;
				Same(LandHudWords::Verdict("Close victory", Algiers), "A VICTORY", "twice the share of a smaller army");
				Algiers.Men[1] = 165000;
				Same(LandHudWords::Verdict("Close victory", Algiers), "A NARROW VICTORY", "less than twice, of as large a one");
				Algiers.Men[1] = 40000; Algiers.MenLost[1] = 6000;
				Same(LandHudWords::Verdict("Close victory", Algiers), "A NARROW VICTORY", "and never where the winner lost more men");
			}
			Same(LandHudWords::Verdict("Orderly withdrawal", Of), "AN ORDERLY WITHDRAWAL", "and an");
			Of.bShow = false;
			Same(LandHudWords::Verdict("Close defeat", Of), "A NARROW DEFEAT", "no numbers to go by");
			Same(LandHudWords::Verdict("", Of), "", "no word, no stamp");
		}
		// (his attacks against the word by his pointer go before all else, once there are two, and a third of those he sent)
		const std::string Side = LandHudWords::DayOf(Rec).Tip, Told = " where your pointer said COSTLY or A BAD TRADE. ";
		Same(LandHudWords::DayOf(Rec, 7, 3).Tip, "You held this ground, and 3 of your 7 attacks went out" + Told + "Let the enemy come to you, and strike only where it says IN YOUR FAVOR.", "a defence, against the word");
		Same(LandHudWords::DayOf(Rec, 2, 2).Tip, "You held this ground, and both your attacks went out" + Told + "Let the enemy come to you, and strike only where it says IN YOUR FAVOR.", "every one of them");
		Same(LandHudWords::DayOf(Rec, 1, 1).Tip, Side, "one alone is no habit");
		Same(LandHudWords::DayOf(Rec, 7, 2).Tip, Side, "nor two among seven");
		Same(LandHudWords::DayOf(Rec, 6, 0).Tip, Side, "nor none at all");
		Rec.Result.Winner = "def";
		Rec.Result.Level = "Decisive defeat";
		Same(LandHudWords::DayOf(Rec).Tip, "", "a clear win needs no tip");
		Same(LandHudWords::DayOf(Rec, 7, 7).Tip, "", "however it was won");
		Rec.Me = 0;
		Same(LandHudWords::DayOf(Rec, 7, 3).Tip, "3 of your 7 attacks went in" + Told + "Look for one where it says IN YOUR FAVOR.", "an attack, against the word");
		Same(LandHudWords::DayOf(Rec, 3, 3).Tip, "All 3 of your attacks went in" + Told + "Look for one where it says IN YOUR FAVOR.", "every one of his attacks");
		Rec.Result.How = "withdrew";
		Same(LandHudWords::DayOf(Rec, 3, 3).Tip, "", "a battle he broke off himself needs none");
		Rec.Result.How = "rout";
		Rec.Me = 1;
		Check(!LandHudWords::DayOf(Live(0)).bShow, "nothing to read");
		Check(LandHudWords::TellsLossesOnly("By the day's end, your attack had lost about 17% of its strength in all, the defence about 11%.")
			&& !LandHudWords::TellsLossesOnly("Your attack was called off after two and a half minutes of fighting."), "the losses' line");
		// (the list on a card without room for all of them)
		LandHudWords::Day Big;
		for (int K = 0; K < 10; ++K)
		{
			LandHudWords::DayUnit U;
			U.Block = K;
			U.Word = K == 3 ? "ALMOST GONE" : K == 5 ? "HARD HIT" : K == 8 ? "FLED" : "STEADY";
			U.bMarked = U.bStory = U.Word != "STEADY";
			U.Left = K == 3 ? 0.2 : K == 5 ? 0.4 : K == 8 ? 0.6 : 0.9;
			U.bBest = K == 7;
			Big.Units.push_back(U);
		}
		LandHudWords::Roll Roll = LandHudWords::RollOf(Big, 10);
		Check(Roll.Units.size() == 10 && Roll.Rest.empty(), "all of them where they fit");
		Roll = LandHudWords::RollOf(Big, 8);
		Check(Roll.Units == std::vector<size_t>({ 3, 5, 7, 8 }), "those with something to tell, in the cards' order");
		Same(Roll.Rest, "The other 6 were steady to the end.", "and the others in a line");
		Roll = LandHudWords::RollOf(Big, 2);
		Check(Roll.Units == std::vector<size_t>({ 3, 7 }), "with room for two: the best and the worst off");
		Same(Roll.Rest, "8 more came off better than these.", "nobody is called steady who was not");
		for (LandHudWords::DayUnit& U : Big.Units)
		{
			U.bMarked = U.bStory = U.bBest = false;
			U.Word = "FELL BACK";
		}
		Roll = LandHudWords::RollOf(Big, 4);
		Check(Roll.Units.empty(), "nobody to single out");
		Same(Roll.Rest, "All 10 fell back in good order.", "one line says it");
		// (a big battle won: most of them never fired, which is no news of any one of them)
		for (size_t K = 0; K < Big.Units.size(); ++K)
		{
			Big.Units[K].Word = K < 6 ? "NEVER FIRED" : K == 9 ? "FLED" : "STEADY";
			Big.Units[K].bMarked = K < 6 || K == 9;
			Big.Units[K].bStory = K == 9;
		}
		Roll = LandHudWords::RollOf(Big, 8);
		Check(Roll.Units == std::vector<size_t>({ 9 }), "the one that fled");
		Same(Roll.Rest, "6 never fired. 3 were steady to the end.", "and the others counted");
		// (an army that came apart: 24 rows of FLED, one under the other, told of nobody)
		{
			LandHudWords::Day Broken;
			for (int K = 0; K < 38; ++K)
			{
				LandHudWords::DayUnit U;
				U.Block = K;
				U.Word = K < 24 ? "FLED" : "FELL BACK";
				U.bMarked = U.bStory = K < 24;
				U.Left = K < 24 ? 0.95 - 0.02 * K : 0.9;
				U.bBest = K == 2;
				Broken.Units.push_back(U);
			}
			Roll = LandHudWords::RollOf(Broken, 24);
			Check(Roll.Units == std::vector<size_t>({ 2, 18, 19, 20, 21, 22, 23 }), "the one that did the most, and the six worst hit of those that fled");
			Same(Roll.Rest, "17 more fled. 14 fell back in good order.", "and the others counted");
			for (size_t K = 24; K < 38; ++K) Broken.Units[K] = Broken.Units[0];
			Roll = LandHudWords::RollOf(Broken, 24);
			Check(Roll.Units.size() == 7, "all of them fled");
			Same(Roll.Rest, "The other 31 fled.", "in a line");
			Roll = LandHudWords::RollOf(Broken, 38);
			Check(Roll.Units.size() == 7 && Roll.Rest == "The other 31 fled.", "and in the same line where there is room for all of them");
			LandHudWords::Day Whole = Broken;
			Whole.Units.resize(38);
			for (LandHudWords::DayUnit& Each : Whole.Units) { Each.Word = "FELL BACK"; Each.bStory = Each.bBest = Each.bMarked = false; }
			Roll = LandHudWords::RollOf(Whole, 60);
			Check(Roll.Units.empty(), "38 units sent back in good order: no row of any");
			Same(Roll.Rest, "All 38 fell back in good order.", "but one line");
			Whole.Units.resize(8);
			Roll = LandHudWords::RollOf(Whole, 60);
			Check(Roll.Units.size() == 8 && Roll.Rest.empty(), "eight have a row each");
		}
		// (HEROIC against the odds alone, as the campaign's card has it)
		LandHudWords::Day Odds;
		Odds.bShow = true;
		Odds.Men[0] = 20000;
		Odds.Men[1] = 29000;
		Same(LandHudWords::Verdict("Heroic victory", Odds), LandHudWords::Verdict("Decisive victory", Odds), "a great win over no more men than that is a decisive one");
		Odds.Men[1] = 30000;
		Check(LandHudWords::Verdict("Heroic victory", Odds) != LandHudWords::Verdict("Decisive victory", Odds), "against half as many again it is heroic");
		Check(!LandHudWords::HintOf("general:endbattle:back").empty() && LandHudWords::HintOf("general:endbattle:back") != LandHudWords::HintOf("general:endbattle:lost"), "and that of him who skips his army's way out");
		// (what becomes of an army sent back whole, by the two bars: the worse off, the worse the word, and never that it
		// lives to fight another day where it hardly ever does)
		auto Says = [](double Own, double Enemy, bool bAttacks, const char* Word) { const LandHudWords::Odds Said = LandHudWords::BackOdds(Own, Enemy, bAttacks); return (Said.Away + " " + Said.Win).find(Word) != std::string::npos; };
		Check(Says(0.0, 0.0, true, "Most armies get away") && Says(0.0, 0.0, false, "Most armies get away") && LandHudWords::BackOdds(0.0, 0.0, true).Win.empty(), "whole, most get away, and nothing is counted yet of how the fight goes");
		Check(Says(0.3, 0.4, true, "Most armies get away") && Says(0.3, 0.05, true, "About half of all armies get away") && Says(0.45, 0.2, true, "one army in four gets away"), "an attacker hurt no worse than the enemy gets away; one hurt alone is chased");
		Check(Says(0.3, 0.4, false, "About half of all armies get away") && Says(0.3, 0.05, false, "one army in four gets away"), "a defender has the attack upon him, and gets away less often");
		Check(Says(0.75, 0.3, true, "Hardly any army gets away") && Says(0.75, 0.3, true, "Hardly any army wins") && Says(0.75, 0.9, true, "one army in four gets away") && Says(0.75, 0.9, true, "About half of all armies win"), "near breaking");
		for (int Tenth = 0; Tenth < 9; ++Tenth)
		{
			const double Own = 0.1 * Tenth;
			const LandHudWords::Chances A = LandHudWords::BackChances(Own, 0.5, true), B = LandHudWords::BackChances(Own + 0.1, 0.5, true), C = LandHudWords::BackChances(Own, 0.6, true), D = LandHudWords::BackChances(Own, 0.5, false);
			Check(B.Away < A.Away && B.Win < A.Win && C.Away > A.Away && C.Win > A.Win && D.Away < A.Away, "each bar the right way");
		}
		Check(!LandHudWords::HintOf("general:skipchase").empty() && LandHudWords::HintOf("general:skipchase") != LandHudWords::HintOf("general:endbattle:lost"), "the way past a chase of his own costs him nothing to say");
		Check(!LandHudWords::HintOf("general:endbattle:lost").empty() && LandHudWords::HintOf("general:endbattle:lost") != LandHudWords::HintOf("general:endbattle"), "the beaten player's own sentence");
	}

	if (Failures) std::printf("%d failures\n", Failures);
	else std::printf("PASS: the plainer screen's words\n");
	return Failures ? 1 : 0;
}
