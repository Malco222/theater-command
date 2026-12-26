// One card for a whole air formation in a big raid (Battle/AirWings), held one by one: Tools/air_screen/wings.sh runs it.

#include "Battle/AirWings.h"

#include <cstdio>
#include <string>

using namespace AirWings;

namespace
{
	int Failures = 0;

	void Check(bool bRight, const std::string& What)
	{
		if (bRight) return;
		++Failures;
		std::printf("FAIL %s\n", What.c_str());
	}

	Squadron One(int Id, const std::string& Name, const std::string& Doing = "FIGHTING", int Aircraft = 30)
	{
		Squadron S;
		S.Id = Id;
		S.Name = Name;
		S.Doing = Doing;
		S.Aircraft = Aircraft;
		return S;
	}

	Squadron Bombers(int Id, const std::string& Name)
	{
		Squadron S = One(Id, Name, "FLYING IN", 200);
		S.bFighter = false;
		return S;
	}

	using Ids = std::vector<int>;
}

int main()
{
	// ---- Whose squadron it is, from every shape of name the rules give one (squadrons.ts, partName). ----
	const char* const Names[][2] = {
		{ "5th Guards Fighter Aviation Division, 2nd Regiment", "5th Guards Fighter Aviation Division" }, { "1st Fighter Aviation Regiment (2 of 3)", "1st Fighter Aviation Regiment" },
		{ "No. 11 Group, 2nd Wing", "No. 11 Group" }, { "II. Gruppe, 1. Jagddivision", "1. Jagddivision" }, { "II./JG 1", "JG 1" }, { "56th Fighter Group A", "56th Fighter Group" },
		{ "56th Fighter Group B", "56th Fighter Group" }, { "No. 1 Wing RCAF (2 of 3)", "No. 1 Wing RCAF" }, { "7th Air Brigade, 1st Sentai", "7th Air Brigade" },
		// (its own: no part of anything)
		{ "56th Fighter Group", "" }, { "JG 1", "" }, { "Akagi fighter patrol", "" }, { "1. Jagddivision", "" }, { "Fliegerkorps X", "" }, { "No. 11 Group", "" }, { "Air Group (Hornet)", "" }, { "", "" } };
	for (const auto& Pair : Names) Check(FormationOf(Pair[0]) == Pair[1], std::string(Pair[0]) + " is of: " + FormationOf(Pair[0]));

	// ---- The raid on Hangchow (17 squadrons, the air tester's recording): eight cards, and a key for each. ----
	std::vector<Squadron> Raid = { Bombers(1, "1st Air Division"), One(2, "1st Sentai (1 of 2)"), One(16, "1st Sentai (2 of 2)"), Bombers(3, "2nd Air Brigade"), One(4, "7th Air Brigade, 1st Sentai"),
		One(17, "7th Air Brigade, 2nd Sentai"), One(18, "7th Air Brigade, 3rd Sentai"), One(5, "2nd Air Division, 1st Sentai"), One(19, "2nd Air Division, 2nd Sentai"), One(20, "2nd Air Division, 3rd Sentai"),
		One(21, "2nd Air Division, 4th Sentai"), One(22, "2nd Air Division, 5th Sentai"), Bombers(6, "3rd Air Division"), Bombers(7, "11th Air Brigade"), One(8, "13th Air Brigade, 1st Sentai"),
		One(23, "13th Air Brigade, 2nd Sentai"), One(24, "13th Air Brigade, 3rd Sentai") };
	const std::vector<Wing> Eight = Cards(Raid, true);
	Check(Eight.size() == 8, "eight cards for seventeen squadrons: " + std::to_string(Eight.size()));
	Check(Eight[0].Name == "1st Air Division" && !Eight[0].Whole() && !Eight[0].bFighter, "a bomber formation is one already");
	Check(Eight[1].Name == "1st Sentai" && Flying(Raid, Eight[1]) == Ids({ 2, 16 }), "its two halves under its own name");
	Check(Eight[4].Name == "2nd Air Division" && Flying(Raid, Eight[4]) == Ids({ 5, 19, 20, 21, 22 }) && Aircraft(Raid, Eight[4]) == 150, "five squadrons of 30");
	Check(Cards(Raid, false).size() == Raid.size(), "the row off: a card each");

	// (the squadrons of a formation need not stand side by side)
	std::vector<Squadron> Mixed = Raid;
	std::swap(Mixed[2], Mixed[16]);
	Check(Cards(Mixed, true).size() == 8 && Flying(Mixed, Cards(Mixed, true)[1]) == Ids({ 2, 16 }), "wherever they stand in the list");

	// ---- Nine or fewer: every squadron has its key, and its card. ----
	const std::vector<Squadron> Few(Raid.begin(), Raid.begin() + 9);
	Check(Cards(Few, true).size() == 9, "nine squadrons, nine cards");
	const std::vector<Squadron> Ten(Raid.begin(), Raid.begin() + 10);
	Check(Cards(Ten, true).size() == 5, "a tenth, and they share: " + std::to_string(Cards(Ten, true).size()));

	// ---- A formation keeps its card and its number as its squadrons go; one of which only one squadron came is that one. ----
	Raid[7].bGone = Raid[8].bGone = true;
	Check(Cards(Raid, true).size() == 8 && Flying(Raid, Cards(Raid, true)[4]) == Ids({ 20, 21, 22 }) && Aircraft(Raid, Cards(Raid, true)[4]) == 90, "the gone are not taken, nor counted");
	std::vector<Squadron> Lone = Raid;
	Lone.push_back(One(30, "9th Air Division, 1st Sentai"));
	// (a strike by one carrier fleet, and by two)
	auto Named = [](const std::vector<std::string>& Of)
	{
		std::vector<Squadron> His;
		for (const std::string& Name : Of) His.push_back({ static_cast<int>(His.size()), Name, false, false, 30, "FLYING IN", false });
		std::string Out;
		for (const Wing& Card : Cards(His, true)) Out += (Out.empty() ? "" : "/") + Card.Name;
		return Out;
	};
	Check(Named({ "Home Fleet carrier fighters", "Home Fleet torpedo planes", "3rd Bomb Group", "Home Fleet dive bombers" }) == "Carrier fighters/Torpedo planes/3rd Bomb Group/Dive bombers",
		"one fleet's aircraft by what they fly: " + Named({ "Home Fleet carrier fighters", "Home Fleet torpedo planes", "3rd Bomb Group", "Home Fleet dive bombers" }));
	Check(Named({ "Home Fleet carrier fighters", "Home Fleet strike wing" }) == "Carrier fighters/Carrier bombers", "over land too");
	Check(Named({ "Home Fleet dive bombers", "Force H dive bombers" }) == "Home Fleet dive bombers/Force H dive bombers", "two fleets keep their names");
	Check(Named({ "Shokaku and Zuikaku dive bombers", "Akagi fighter patrol" }) == "Shokaku and Zuikaku dive bombers/Akagi fighter patrol", "and one alone");
	Check(Cards(Lone, true).back().Name == "9th Air Division, 1st Sentai", "one squadron alone keeps its whole name: " + Cards(Lone, true).back().Name);

	// ---- What the card says they do. ----
	auto Says = [](const std::vector<Squadron>& Of) { Wing Card; for (size_t K = 0; K < Of.size(); ++K) Card.Of.push_back(static_cast<int>(K)); return DoingOf(Of, Card); };
	Doing D = Says({ One(1, "a"), One(2, "b"), One(3, "c") });
	Check(D.Word == "FIGHTING" && D.Say == 3 && D.All == 3 && !D.bWarn, "all alike");
	D = Says({ One(1, "a", "ESCORTING"), One(2, "b"), One(3, "c") });
	Check(D.Word == "FIGHTING" && D.Say == 2 && D.All == 3, "the most of them");
	std::vector<Squadron> Low = { One(1, "a"), One(2, "b"), One(3, "c"), One(4, "d", "AMMO LOW") };
	Low[3].bWarn = true;
	Check(Says(Low).Word == "FIGHTING", "one in four short of ammunition is no word for all");
	Low[2] = Low[3];
	Check(Says(Low).Word == "AMMO LOW" && Says(Low).Say == 2 && Says(Low).bWarn, "two in four is");
	std::vector<Squadron> Out = { One(1, "a", "LANDED"), One(2, "b", "GONE") };
	Check(Says(Out).All == 2, "none gone yet");
	Out[0].bGone = Out[1].bGone = true;
	Check(Says(Out).All == 0 && Says(Out).Word == "LANDED", "all gone: the first one's last word");

	std::printf(Failures ? "air_wings_test: %d FAILED\n" : "air_wings_test: all well\n", Failures);
	return Failures ? 1 : 0;
}
