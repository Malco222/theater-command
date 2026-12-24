// The plainer battle screen's words' cloud test (release 2, row clearhud; Brian, 24 December 2026: "making sure the
// gameplay during the battles is easy and fun"). Battle/LandHudWords is plain C++, so what the screen relies on is held
// here:
//  - the aim: an attacker breaks the enemy, a defender holds, the time is the day's less the clock, whole before the
//    battle begins, marked in its last minute; a broken army, an army falling back and a battle over say so or nothing;
//  - the dispatches: several of one kind and side within five seconds are one line with their number, one alone keeps the
//    rules' own words, the two sides are never told together, a line is gone nine seconds after its last, and where there
//    are too many the small news goes first;
//  - every button the screen draws in a battle has its sentence, and a unit's card, which has a plate of its own, none.
// Usage: land_hud_words_test <LandBattleScreen.cpp>

#include "Battle/LandHudWords.h"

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
		Rec.bOver = true;
		Same(LandHudWords::AimAt(Rec, 90.0, false).Line(), "", "the battle over");
		LandFeed::Recording Def = Live(1);
		Same(LandHudWords::AimAt(Def, 8.0, false).Line(), "HOLD YOUR GROUND" + Dot + "5:52 LEFT", "a defence");
		Def.bSetup = true;
		Same(LandHudWords::AimAt(Def, 0.0, false).Line(), "HOLD YOUR GROUND" + Dot + "FOR 6:00", "a defence set out");
		Def.bLive = false;
		Same(LandHudWords::AimAt(Def, 0.0, false).Line(), "", "a film has no aim");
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
	if (Failures) std::printf("%d failures\n", Failures);
	else std::printf("PASS: the plainer screen's words\n");
	return Failures ? 1 : 0;
}
