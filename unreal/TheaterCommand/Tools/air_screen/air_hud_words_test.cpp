// The plainer air battle screen's words (Battle/AirHudWords), held one by one: Tools/air_screen/hud_words.sh runs it with
// the screen's own source, whose buttons it reads for the last check.

#include "Battle/AirHudWords.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>

namespace
{
	int Failures = 0;

	void Check(bool bRight, const std::string& What)
	{
		if (bRight) return;
		++Failures;
		std::printf("FAIL %s\n", What.c_str());
	}

	void Same(const std::string& Is, const std::string& Want, const std::string& What)
	{
		if (Is == Want) return;
		++Failures;
		std::printf("FAIL %s\n  is   \"%s\"\n  want \"%s\"\n", What.c_str(), Is.c_str(), Want.c_str());
	}

	AirFeed::Sky Over(const std::string& Kind, const std::string& Name, const std::string& Fleet = std::string())
	{
		AirFeed::Sky Board;
		Board.PlaceKind = Kind;
		Board.PlaceName = Name;
		Board.FleetName = Fleet;
		return Board;
	}

	AirFeed::Top Lost(int Att, int Def, double Worth, double Ratio)
	{
		AirFeed::Top Head;
		Head.LostAtt = Att;
		Head.LostDef = Def;
		Head.Worth = Worth;
		Head.Ratio = Ratio;
		return Head;
	}
}

int main(int Count, char** Words)
{
	const std::string Dot = "  \xC2\xB7  ";
	// ---- The aim ----
	{
		using AirHudWords::AimAt;
		Same(AimAt(Over("city", "Bremen"), 0, false, "OVER THE TARGET IN 4:12").Line(), "HIT BREMEN AND BRING THE BOMBERS HOME" + Dot + "OVER THE TARGET IN 4:12", "a raid on a city");
		Same(AimAt(Over("city", "Bremen"), 1, false, "").Line(), "STOP THE RAID ON BREMEN", "a city defended");
		Same(AimAt(Over("city", "Bremen"), 1, false, "BOMBERS ARRIVE IN 4:12").Line(), "STOP THE RAID ON BREMEN" + Dot + "BOMBERS ARRIVE IN 4:12", "with the raiders' countdown");
		Same(AimAt(Over("harbour", "Pearl Harbor"), 0, false, "").Line(), "HIT THE SHIPS AT PEARL HARBOR AND GET HOME", "a raid on a harbour");
		Same(AimAt(Over("fleet", "Midway", "Mobile Force"), 0, false, "").Line(), "HIT THE MOBILE FORCE AND GET HOME", "a raid on a fleet");
		AirFeed::Sky Ruhr = Over("city", "Ruhr");
		Ruhr.Title = "The air battle over the Ruhr";
		Same(AimAt(Ruhr, 0, false, "").Line(), "HIT THE RUHR AND BRING THE BOMBERS HOME", "a place whose name takes the article, as the title has it");
		Same(AimAt(Ruhr, 1, false, "").Line(), "STOP THE RAID ON THE RUHR", "and for its defender");
		Same(AimAt(Over("fleet", "the Tyrrhenian Sea", "Force H"), 0, false, "").Line(), "HIT FORCE H AND GET HOME", "a force has no THE");
		Same(AimAt(Over("fleet", "Midway", "Mobile Force"), 1, false, "").Line(), "KEEP THE BOMBERS OFF THE SHIPS", "a fleet defended");
		Same(AimAt(Over("ground", "Caen"), 1, false, "").Line(), "KEEP THE BOMBERS OFF YOUR TROOPS", "troops defended");
		Same(AimAt(Over("superiority", "Kent"), 0, false, "").Line(), "WIN THE SKY OVER KENT", "a fight for the sky");
		AirFeed::Sky Fields = Over("superiority", "Lorraine");
		Fields.bFields = true;
		Same(AimAt(Fields, 0, false, "").Line(), "WIN THE SKY OVER LORRAINE", "fighters, and bombers for the airfields");
		Fields.bFieldsAlone = true;
		Same(AimAt(Fields, 0, false, "").Line(), "HIT THE AIRFIELDS OF LORRAINE AND GET HOME", "bombers alone against the airfields");
		Same(AimAt(Fields, 1, false, "").Line(), "KEEP THE BOMBERS OFF YOUR AIRFIELDS", "the airfields defended");
		Check(AirHudWords::BarSays(Fields).find("airfields") != std::string::npos && AirHudWords::BarSays(Over("superiority", "Kent")).find("airfields") == std::string::npos, "the bar's note names the airfields where bombs fall on them");
		Same(AimAt(Over("city", ""), 0, false, "").Line(), "HIT THE TARGET AND BRING THE BOMBERS HOME", "a place without a name");
		using AirHudWords::Stage;
		Same(AimAt(Over("city", "Kent"), 1, false, "", Stage::Bombed).Line(), "MAKE THEM PAY ON THEIR WAY HOME", "nothing left to stop once the bombs have fallen");
		Same(AimAt(Over("city", "Kent"), 1, false, "", Stage::TurnedBack).Line(), "THE RAID IS STOPPED: MAKE THEM PAY ON THE WAY HOME", "every bomber turned back");
		Same(AimAt(Over("city", "Kent"), 1, false, "", Stage::Over).Line(), "THE RAID IS OVER: YOUR FIGHTERS ARE GOING HOME", "nobody left up to make them pay");
		Same(AimAt(Over("city", "Bremen"), 0, false, "LEAVING THE TARGET AREA IN 1:05", Stage::Bombed).Line(), "BRING THE BOMBERS HOME" + Dot + "LEAVING THE TARGET AREA IN 1:05", "the raider's half that is left");
		Same(AimAt(Over("fleet", "Midway", "Mobile Force"), 0, false, "", Stage::Bombed).Line(), "BRING YOUR AIRCRAFT HOME", "after an attack on ships");
		Same(AimAt(Over("superiority", "Kent"), 0, false, "", Stage::Bombed).Line(), "WIN THE SKY OVER KENT", "a fight for the sky goes on after its bombs");
		Same(AimAt(Fields, 1, false, "", Stage::Bombed).Line(), "MAKE THEM PAY ON THEIR WAY HOME", "bombers alone against the airfields are a raid");
		Same(AimAt(Over("superiority", "Kent"), 0, false, "", Stage::Over).Line(), "THE FIGHT IS OVER: YOUR FIGHTERS ARE GOING HOME", "a fight for the sky with nobody left to fight");
		Same(AimAt(Over("superiority", "Kent"), 1, false, "", Stage::Over).Line(), "THE FIGHT IS OVER: YOUR FIGHTERS ARE GOING HOME", "and for its defender");
		Same(AimAt(Over("superiority", "Kent"), 1, false, "", Stage::TurnedBack).Line(), "THE ENEMY IS TURNING FOR HOME", "a sky held, his fighters still up");
		Same(AimAt(Over("superiority", "Kent"), 0, false, "", Stage::TurnedBack).Line(), "WIN THE SKY OVER KENT", "its bombers turned back, its fighters fight on");
	}
	// ---- How it stands ----
	{
		using AirHudWords::StandingOf;
		const AirFeed::Sky City = Over("city", "Bremen"), Fleet = Over("fleet", "Midway", "Mobile Force");
		AirHudWords::Standing At = StandingOf(City, Lost(0, 0, 0.0, 1.0), 0, "German", false, 0, 0, -1);
		Same(At.Word, "NO LOSSES YET", "nothing lost yet");
		Check(At.Way == 0, "nobody ahead yet");
		At = StandingOf(City, Lost(16, 1, 0.0, 0.42), 0, "German", true, 0, 0, -1);
		Same(At.Word + ": " + At.Why, "SO FAR: Aircraft lost: yours 16, German 1" + Dot + "The bombs are still to fall", "its bombs aboard: the losses, no verdict yet");
		Check(At.Way == 0, "nobody ahead while the bombs are still to count");
		At = StandingOf(City, Lost(16, 1, 0.0, 0.42), 1, "American", true, 0, 0, -1);
		Same(At.Word + ": " + At.Why, "SO FAR: Aircraft lost: yours 1, American 16" + Dot + "The bombs are still to fall", "the same to the defender");
		// (no clock on the raid, nothing falling: the rules' scale as it stands)
		At = StandingOf(City, Lost(16, 1, 0.0, 0.42), 0, "German", false, 0, 0, -1);
		Check(At.Word == "BEHIND SO FAR" && At.Way == -1, "behind where no bombs are to come");
		// (a fight for the sky has no bombs to wait for)
		At = StandingOf(Over("superiority", "Kent"), Lost(16, 1, 0.0, 0.42), 0, "German", true, 0, 0, -1);
		Check(At.Word == "BEHIND SO FAR" && At.Way == -1, "a fight for the sky is weighed at once");
		// (but bombers in it go for the airfields, and those bombs count: Lorraine, June 1940, 144 bombers lost for 6 fighters
		// read BEHIND SO FAR and YOU LOST, and the card then a decisive victory)
		AirFeed::Sky Fields = Over("superiority", "Lorraine");
		Fields.bFields = Fields.bFieldsAlone = true;
		At = StandingOf(Fields, Lost(76, 2, 0.0, 0.14), 0, "French", true, 0, 0, -1);
		Same(At.Word + ": " + At.Why, "SO FAR: Aircraft lost: yours 76, French 2" + Dot + "The bombs are still to fall", "the airfields, the bombs aboard");
		At = StandingOf(Fields, Lost(144, 6, 299.0, 2.04), 0, "French", false, 0, 0, -1);
		Same(At.Word + ": " + At.Why, "AHEAD SO FAR: Aircraft lost: yours 144, French 6" + Dot + "Airfield damage worth 299 aircraft", "the airfields hit");
		// (Midway: fewer enemy aircraft down than his, and ahead by the carriers alone. The ships are said)
		At = StandingOf(Fleet, Lost(25, 6, 80.0, 2.7), 0, "Japanese", false, 4, 3, -1);
		Same(At.Word + ": " + At.Why, "AHEAD SO FAR: Aircraft lost: yours 25, Japanese 6" + Dot + "Ships hit: 4, sunk: 3", "ahead by the ships");
		// (the film critic's A7, 25 December 2026: a carrier lost to fire floats upright under her flames to the battle's end,
		// and the plate said "sunk: 1" over her. She is ablaze; "sunk" is kept for the ends that go under)
		At = StandingOf(Fleet, Lost(25, 6, 80.0, 2.7), 0, "Japanese", false, 4, 3, -1, false, 1);
		Same(At.Word + ": " + At.Why, "AHEAD SO FAR: Aircraft lost: yours 25, Japanese 6" + Dot + "Ships hit: 4, sunk: 2, ablaze: 1", "a ship that burns out is not told as sunk");
		At = StandingOf(Fleet, Lost(25, 6, 27.0, 1.2), 0, "Japanese", false, 1, 1, -1, false, 1);
		Same(At.Word + ": " + At.Why, "AHEAD SO FAR: Aircraft lost: yours 25, Japanese 6" + Dot + "Ships hit: 1, ablaze: 1", "the one ship lost is ablaze: no word of a sinking");
		At = StandingOf(Fleet, Lost(25, 6, 27.0, 1.2), 0, "Japanese", false, 1, 1, -1, false, 5);
		Check(At.Why.find("sunk") == std::string::npos && At.Why.find("ablaze: 1") != std::string::npos, "never more ablaze than lost");
		// (what the bombs did still to be seen: said so, and no more)
		At = StandingOf(Fleet, Lost(25, 6, 0.0, 0.46), 0, "Japanese", false, 0, 0, -1, true);
		Same(At.Word + ": " + At.Why, "SO FAR: Aircraft lost: yours 25, Japanese 6" + Dot + "The attack on the ships is going in", "the torpedoes on their way");
		At = StandingOf(Fleet, Lost(25, 6, 27.0, 1.2), 0, "Japanese", false, 1, 1, -1, true);
		Same(At.Word + ": " + At.Why, "AHEAD SO FAR: Aircraft lost: yours 25, Japanese 6" + Dot + "Ships hit: 1, sunk: 1", "the first of them down");
		// (the last bomb down and nothing struck: said to the raider and to the defender, and not before)
		At = StandingOf(Fleet, Lost(25, 6, 0.0, 0.46), 0, "Japanese", false, 0, 0, -1, false, 0, -1.0, true);
		Check(At.Why == "Aircraft lost: yours 25, Japanese 6" + Dot + "No ship hit", "no ship hit: " + At.Why);
		At = StandingOf(Fleet, Lost(25, 6, 0.0, 0.46), 1, "American", false, 0, 0, -1, false, 0, -1.0, true);
		Check(At.Why == "Aircraft lost: yours 6, American 25" + Dot + "No ship hit", "nor to the defender: " + At.Why);
		At = StandingOf(Fleet, Lost(25, 6, 0.0, 0.46), 1, "American", false, 0, 0, -1);
		Check(At.Why == "Aircraft lost: yours 6, American 25", "a defender whose raid is still to bomb: " + At.Why);
		At = StandingOf(City, Lost(25, 6, 0.0, 0.46), 0, "German", false, 0, 0, -1, false, 0, -1.0, true);
		Check(At.Why == "Aircraft lost: yours 25, German 6", "a town has no ships: " + At.Why);
		At = StandingOf(City, Lost(16, 1, 0.0, 0.42), 0, "German", false, 0, 0, -1, true);
		Same(At.Word + ": " + At.Why, "SO FAR: Aircraft lost: yours 16, German 1" + Dot + "The bombs are falling", "the bombs on their way down");
		At = StandingOf(City, Lost(9, 7, 0.0, 0.8), 0, "German", false, 0, 0, 1);
		Check(At.Word == "YOU LOST" && At.Way == -1, "the raid lost");
		At = StandingOf(City, Lost(9, 7, 0.0, 0.8), 1, "American", false, 0, 0, 1);
		Check(At.Word == "YOU WON" && At.Way == 1, "the defence won");
		Same(AirHudWords::ChanceLine(0.56, 0.274), "Your chance now: about 27% (56% before takeoff)", "the chance");
		Same(AirHudWords::ChanceLine(-1.0, 0.274), "Your chance now: about 27%", "the chance without a card");
		Same(AirHudWords::ChanceLine(0.56, 0.997, true), "Chance: almost certain", "the chance in a small window");
		// (a figure never claims to be sure, and the start is left out where nothing has changed: the screens' tester, 26 December 2026)
		Same(AirHudWords::ChanceLine(0.0, 0.0), "Your chance now: almost none", "no chance, then as now");
		Same(AirHudWords::ChanceLine(0.56, 0.004), "Your chance now: almost none (56% before takeoff)", "a chance gone");
		Same(AirHudWords::ChanceLine(0.41, 0.997), "Your chance now: almost certain (41% before takeoff)", "as good as won");
		Same(AirHudWords::ChanceLine(1.0, 0.8), "Your chance now: about 80% (almost certain before takeoff)", "a sure thing no more");
		Same(AirHudWords::ChanceLine(0.274, 0.271), "Your chance now: about 27%", "the same as at the start");
		// ---- A defender has no countdown: no verdict until a bomb has counted or the raid has turned for home; and never
		// against the forecast over it (Midway as the Japanese: AHEAD SO FAR in green beside "about 0%") ----
		At = StandingOf(Fleet, Lost(25, 6, 0.0, 0.46), 1, "American", false, 0, 0, -1);
		Same(At.Word + ": " + At.Why, "SO FAR: Aircraft lost: yours 6, American 25", "defending, the raid on its way");
		AirFeed::Top Home = Lost(25, 6, 0.0, 0.46);
		Home.bWinding = true;
		At = StandingOf(Fleet, Home, 1, "American", false, 0, 0, -1);
		Check(At.Word == "AHEAD SO FAR" && At.Way == 1, "defending, the raid turned for home with nothing done");
		At = StandingOf(City, Lost(72, 3, 0.0, 0.6), 1, "German", false, 0, 0, -1, false, 0, 0.8, true);
		Check(At.Way == 1 && At.Word == "AHEAD SO FAR", "the bombs all down and no harm done: the defender is told that he is ahead while the last of them are still fought");
		At = StandingOf(City, Lost(16, 1, 0.5, 0.42), 1, "American", false, 0, 0, -1, false, 0, 0.02);
		Check(At.Word == "SO FAR" && At.Way == 0, "never ahead beside almost no chance");
		At = StandingOf(City, Lost(16, 1, 0.5, 0.42), 0, "German", false, 0, 0, -1, false, 0, 0.98);
		Check(At.Word == "SO FAR" && At.Way == 0, "never behind beside an almost certain win");
		At = StandingOf(City, Lost(16, 1, 0.5, 0.42), 0, "German", false, 0, 0, -1, false, 0, 0.45);
		Check(At.Word == "BEHIND SO FAR" && At.Way == -1, "behind beside an even chance");
		// ---- Nobody left to fight: nothing more is to come, so no "so far" under THE FIGHT IS OVER ----
		At = StandingOf(City, Lost(82, 35, 0.0, 0.6), 1, "French", false, 0, 0, -1, false, 0, 0.9, true, true);
		Same(At.Word + ": " + At.Why, "AHEAD: Aircraft lost: yours 35, French 82", "ahead, and that is all");
		At = StandingOf(City, Lost(16, 1, 0.5, 0.42), 0, "German", false, 0, 0, -1, false, 0, 0.45, true, true);
		Check(At.Word == "BEHIND" && At.Way == -1, "behind, and that is all");
		At = StandingOf(City, Lost(16, 1, 0.5, 0.42), 1, "American", false, 0, 0, -1, false, 0, 0.02, true, true);
		Check(At.Word.empty() && At.Way == 0, "no verdict against the forecast: the losses alone");
		// ---- The clock's fast run as a notice; the verdict in the land battle's words ----
		Same(AirHudWords::FastSays("\xC3\x97" "10 UNTIL THE FORMATIONS MEET"), "Running fast until the fighters meet", "the clock runs on by itself");
		Same(AirHudWords::FastSays("\xC3\x97" "10 UNTIL THE LAST ARE HOME"), "Running fast until the last are home", "and on the way home");
		Same(AirHudWords::FastSays("PAUSED"), "PAUSED", "any other tag as it is");
		Same(AirHudWords::Verdict("CLOSE VICTORY", 1.3), "A NARROW VICTORY", "a narrow one");
		Same(AirHudWords::Verdict("CLOSE VICTORY", 1.8), "A VICTORY", "a clear one");
		Same(AirHudWords::Verdict("CLOSE VICTORY", 0.4), "A VICTORY", "a clear one, defending");
		Same(AirHudWords::Verdict("CLOSE DEFEAT", 0.9), "A NARROW DEFEAT", "a narrow defeat");
		Same(AirHudWords::Verdict("DECISIVE DEFEAT", 0.3), "A DECISIVE DEFEAT", "a heavy one");
	}
	// ---- The bar turning, told once ----
	{
		AirHudWords::Swing Bar;
		Same(Bar.Read(1.0, 0.0, 0, 0), "", "nothing lost, nothing told");
		Same(Bar.Read(0.5, 0.0, 12, 0), "", "the first lead is no turning");
		Same(Bar.Read(0.95, 0.0, 14, 0), "", "level again");
		Same(Bar.Read(0.6, 0.0, 16, 0), "", "behind as before");
		Same(Bar.Read(2.7, 80.0, 31, 0), "The bombs have struck home: you are ahead now.", "turned by the bombs");
		Same(Bar.Read(2.8, 80.0, 33, 0), "", "told once");
		Same(Bar.Read(0.7, 80.0, 90, 0), "The losses have turned against you: you are behind now.", "turned by the losses");
		AirHudWords::Swing Theirs;
		Theirs.Read(0.5, 0.0, 12, 1);
		Same(Theirs.Read(2.7, 80.0, 31, 1), "The bombs have struck home: you are behind now.", "the same to the defender");
	}
	// ---- The dispatches gathered ----
	{
		AirHudWords::Feed Heard;
		const std::string Bomb = "303rd Bomb Group";
		Heard.Say("air:lost", "A B-17 of the 303rd Bomb Group goes down, 9 parachutes.", 0, 2, true);
		Heard.Step(2.0);
		Heard.Say("air:lost", "A B-17 of the 303rd Bomb Group goes down, one parachute.", 0, 2, true);
		Heard.Step(2.0);
		Heard.Say("air:lost", "A B-17 of the 303rd Bomb Group goes down.", 0, 2, true);
		Check(Heard.Lines().size() == 1, "three losses of a squadron are one line");
		if (Heard.Lines().size() == 1) Same(AirHudWords::LineOf(Heard.Lines()[0], Bomb), "3 aircraft of the 303rd Bomb Group go down, 10 parachutes.", "three losses told as one");
		Heard.Say("air:lost", "A P-51 of the 354th Fighter Group goes down.", 0, 1, true);
		Check(Heard.Lines().size() == 2, "another squadron's loss is its own line");
		Heard.Say("contact", "Dawn Flight is in a fight.", 0, 1, true);
		Heard.Say("contact", "Dawn Flight is in a fight.", 0, 1, true);
		Heard.Say("contact", "Dusk Flight is in a fight.", 0, 2, true);
		Heard.Say("contact", "Red Flight is in a fight.", 1, 7, false);
		{
			AirHudWords::Feed Back;
			Back.Say("air:back", "Dawn Flight goes back to the bombers.", 0, 1, true);
			Check(AirHudWords::LineOf(AirHudWords::Newest(Back.Lines(), 1).front(), "Dawn Flight") == "Dawn Flight goes back to the bombers.", "one squadron back in its own words");
			Back.Say("air:back", "Dusk Flight goes back to the bombers.", 0, 2, true);
			const std::string Both = AirHudWords::LineOf(AirHudWords::Newest(Back.Lines(), 1).front(), "Dusk Flight");
			Check(Both == "2 of your squadrons go back to the bombers.", "two in one line: " + Both);
		}
		{
			// (over the Ruhr five fighter wings were late at the rendezvous within a second, four lines of three rows each)
			AirHudWords::Feed Day;
			const std::string Late = " is late at the rendezvous: the bombers fly on alone for now.";
			Day.Say("air:day", "A mostly cloudy sky over the Ruhr, cloudier than usual for February.", -1, -1, false);
			Day.Say("air:day", "No. 11 Group, 1st Wing" + Late, 0, 1, true);
			Day.Say("air:day", "No. 11 Group, 2nd Wing has missed the rendezvous: the bombers go on without it.", 0, 2, true);
			Same(AirHudWords::LineOf(Day.Lines()[1], ""), "No. 11 Group, 1st Wing" + Late, "one late in its own words");
			Day.Say("air:day", "No. 9 Group, 1st Wing" + Late, 0, 3, true);
			Day.Say("air:day", "The Home Fleet's carrier fighters are late at the rendezvous: the bombers fly on alone for now.", 0, 4, true);
			Check(Day.Lines().size() == 3, "the weather, the late and the lost: three lines");
			if (Day.Lines().size() == 3) Same(AirHudWords::LineOf(Day.Lines()[1], ""), "3 of your squadrons are late at the rendezvous: the bombers fly on alone for now.", "three late told as one");
			Day.Say("air:engage", "No. 12 Group, 1st Wing has broken away from No. 97 Group to take on the attackers.", 0, 5, true);
			Day.Say("air:engage", "No. 9 Group, 4th Wing has broken away from No. 95 Group to take on the attackers.", 0, 6, true);
			Same(AirHudWords::LineOf(Day.Lines().back(), ""), "2 of your squadrons have broken away from the bombers to take on the attackers.", "two that break away");
			Day.Say("air:hold", "The guns of Lorraine hold their fire as the French Groupement de Chasse 3 (1 of 7) goes in on Kampfgeschwader 2.", 0, 2, true);
			Day.Say("air:hold", "The guns of Lorraine hold their fire as the French Groupement de Chasse 3 (7 of 7) goes in on Kampfgeschwader 1.", 0, 1, true);
			Same(AirHudWords::LineOf(Day.Lines().back(), ""), "2 of your squadrons are left to the fighters while the guns below hold their fire.", "guns silent for two");
			Check(AirHudWords::Small(Day.Lines().back().What), "small news");
			// (a dive says of both that they are in a fight)
			AirHudWords::Feed Dive;
			Dive.Say("air:bounce", "The German I. Gruppe, 8. Jagddivision dives on the Home Fleet's carrier fighters from above.", 1, 7, false);
			Dive.Say("contact", "The Home Fleet's carrier fighters are in a fight.", 0, 4, true);
			Dive.Say("contact", "The German I. Gruppe, 8. Jagddivision is in a fight.", 1, 7, false);
			Check(Dive.Lines().size() == 1, "a dive and no two lines more of the same fight");
			Dive.Say("contact", "No. 9 Group, 5th Wing is in a fight.", 0, 8, true);
			Check(Dive.Lines().size() == 2, "a fight no dive told of is told");
		}
		{
			// (ships going down: the great ones by name, which "4 enemy ships are sinking or wrecked." had left out)
			AirHudWords::Feed Sea;
			Sea.Say("air:ship-sunk", "The battleship Idaho blows up.", 0, 2, true);
			Same(AirHudWords::LineOf(Sea.Lines()[0], ""), "The battleship Idaho blows up.", "one ship in the battle's own words");
			Sea.Say("air:ship-sunk", "An American destroyer breaks in two.", 0, 2, true);
			Same(AirHudWords::LineOf(Sea.Lines()[0], ""), "The battleship Idaho and one more enemy ship are sinking or wrecked.", "a named ship and one more");
			Sea.Say("air:ship-sunk", "An American cruiser goes down.", 0, 3, true);
			Sea.Say("air:ship-sunk", "The carrier Wasp is ablaze from end to end and cannot be saved.", 0, 3, true);
			Same(AirHudWords::LineOf(Sea.Lines()[0], ""), "The battleship Idaho, the carrier Wasp and 2 more enemy ships are sinking or wrecked.", "two named and two more");
			AirHudWords::Feed Two;
			Two.Say("air:ship-sunk", "The battlecruiser Hood rolls over.", 1, 9, false);
			Two.Say("air:ship-sunk", "The battleship West Virginia settles on the bottom.", 1, 9, false);
			Same(AirHudWords::LineOf(Two.Lines()[0], ""), "The battlecruiser Hood and the battleship West Virginia are sinking or wrecked.", "two named alone");
			Two.Say("air:ship-sunk", "One of your cruisers goes down.", 1, 9, false);
			Same(AirHudWords::LineOf(Two.Lines()[0], ""), "The battlecruiser Hood, the battleship West Virginia and one more of your ships are sinking or wrecked.", "his own");
			AirHudWords::Feed Plain;
			Plain.Say("air:ship-sunk", "An American destroyer breaks in two.", 0, 2, true);
			Plain.Say("air:ship-sunk", "An American destroyer breaks in two.", 0, 2, true);
			Same(AirHudWords::LineOf(Plain.Lines()[0], ""), "2 enemy ships are sinking or wrecked.", "none known by name");
		}
		Check(Heard.Lines().size() == 4, "a kind of news is a line for each side");
		if (Heard.Lines().size() == 4)
		{
			Same(AirHudWords::LineOf(Heard.Lines()[2], ""), "2 of your squadrons are in a fight.", "two squadrons told as one");
			Same(AirHudWords::LineOf(Heard.Lines()[3], ""), "Red Flight is in a fight.", "one alone keeps the battle's words");
		}
		Heard.Step(AirHudWords::Feed::Together);
		Heard.Say("air:lost", "A B-17 of the 303rd Bomb Group goes down.", 0, 2, true);
		Check(Heard.Lines().size() == 5, "a later loss is a line of its own");
		Heard.Say("air:straggle", "A B-17 of the 303rd Bomb Group falls behind.", 0, 2, true);
		const std::vector<AirHudWords::Told> Few = AirHudWords::Newest(Heard.Lines(), 5);
		Check(Few.size() == 5, "five at the most");
		for (const AirHudWords::Told& T : Few) Check(T.What != "air:straggle", "the small news goes first");
		Heard.Step(AirHudWords::Feed::Stays + AirHudWords::Feed::Fades);
		Check(Heard.Lines().empty(), "nothing once they have faded");
	}
	// ---- The buttons: every action the screen draws a button for has its sentence, but for those that need none (a card
	// shows its squadron, the film's arrows and a question's answers say all). ----
	{
		std::ifstream In(Count > 1 ? Words[1] : "");
		std::stringstream Whole;
		Whole << In.rdbuf();
		const std::string Source = Whole.str();
		Check(!Source.empty(), "the screen's source is read");
		std::set<std::string> Seen;
		const std::regex Order("Orders\\.Add\\(\\{ TEXT\\(\"[^\"]*\"\\), TEXT\\(\"[^\"]*\"\\), TEXT\\(\"([a-z]+)\"\\)"), Pressed("Press\\([^;]*, TEXT\\(\"([a-z]+)\"\\)\\);"), Paced("TEXT\\(\"(speed:[0-9.]+)\"\\)");
		for (const std::regex* Named : { &Order, &Pressed, &Paced })
		{
			for (std::sregex_iterator It(Source.begin(), Source.end(), *Named), End; It != End; ++It) Seen.insert((*It)[1]);
		}
		Check(Seen.size() > 16, "the screen names its buttons: " + std::to_string(Seen.size()));
		for (const std::string& One : Seen) Check(!AirHudWords::HintOf(One).empty(), "no sentence for " + One);
		Check(AirHudWords::HintOf("group:3").empty(), "a card has none");
		Check(AirHudWords::HintOf("high", true).find("bombs fall wider") != std::string::npos && AirHudWords::HintOf("low", true).find("bombs fall closer") != std::string::npos
			&& AirHudWords::HintOf("high").find("bombs") == std::string::npos && AirHudWords::HintOf("middle", true) == AirHudWords::HintOf("middle"), "by night a height says what it does to the bombs");
		Check(AirHudWords::HintOf("high", false, true).find("bombs fall wider") != std::string::npos && AirHudWords::HintOf("low", false, true).find("bombs fall closer") != std::string::npos
			&& AirHudWords::HintOf("middle", false, true) == AirHudWords::HintOf("middle") && AirHudWords::HintOf("hold", false, true) == AirHudWords::HintOf("hold"), "with bombers in hand by day as well");
		// (what an order does, the row flyOrderWords: only orders of the screen's own, short enough for the line over them, and
		// a defender, who has no bombers of his own, is told of none)
		for (const char* One : { "close", "ahead", "hunt", "hold", "low" })
		{
			Check(Seen.count(One) == 1, std::string("the screen has the order ") + One);
			for (const bool bDefends : { false, true })
			{
				const std::string Says = AirHudWords::OrderSays(One, bDefends);
				Check(!Says.empty() && Says.back() == '.' && Says.size() <= 110, std::string("what it does, in one line: ") + One + ": " + Says);
			}
		}
		Check(AirHudWords::OrderSays("hunt", true).find("They leave the bombers") == std::string::npos && AirHudWords::OrderSays("hold", true).find("bombers") == std::string::npos, "a defender has no bombers to leave");
		Check(AirHudWords::OrderSays("group:3", false).empty() && AirHudWords::OrderSays("map", false).empty(), "a button that is no order has none");
	}
	// ---- What the thing under the pointer is for: told once the pointer rests on it, long enough to read, then gone. ----
	{
		const std::string Long = "303rd Bomb Group, 12 B-17s. Click to take it in hand (Shift adds it), double click to fly behind it.";
		Check(AirHudWords::HintShown(0.0, Long.size()) <= 0.0, "nothing while the pointer passes over");
		Check(AirHudWords::HintShown(0.3, Long.size()) >= 1.0, "there as soon as it rests");
		Check(AirHudWords::HintShown(static_cast<double>(Long.size()) / 12.0, Long.size()) >= 1.0, "a slow reader reads it to its end");
		Check(AirHudWords::HintShown(3.5, 4) >= 1.0, "a short one stays long enough to be noticed");
		Check(AirHudWords::HintShown(13.0, 1000) <= 0.0 && AirHudWords::HintShown(1.0e9, Long.size()) <= 0.0, "and none stays under a mouse that lies still");
		double Was = 1.0, Drop = 0.0;
		for (double T = 0.3; T < 20.0; T += 1.0 / 60.0)
		{
			const double Is = AirHudWords::HintShown(T, Long.size());
			Check(Is <= Was && Is >= 0.0, "it only fades");
			Drop = std::max(Drop, Was - Is);
			Was = Is;
		}
		Check(Drop < 0.05, "and never at a stroke");
	}
	// ---- A squadron's shorter names: whatever is cut away, what tells it from its neighbors stays. (Names as the campaign's
	// raids bring them: src/battle/air/squadrons.ts partName over data/campaign/air-names.json.) ----
	{
		auto Within = [](const std::string& Name, size_t Room)
		{
			// (letters, an accented one of two bytes as one)
			auto Letters = [](const std::string& Text) { return static_cast<size_t>(std::count_if(Text.begin(), Text.end(), [](char C) { return (static_cast<unsigned char>(C) & 0xC0) != 0x80; })); };
			if (Letters(Name) <= Room) return Name;
			std::string Last = Name;
			for (const AirHudWords::ShortName& One : AirHudWords::ShorterNames(Name))
			{
				if (Letters(One.Text) <= Room) return One.Text;
				Last = One.Text;
			}
			return Last.substr(0, Room - 3) + "...";
		};
		const std::vector<std::pair<std::string, std::string>> OnACard = { { "Groupement de Chasse 3 (4 of 10)", "4th GC 3" }, { "Groupement de Chasse 3 (10 of 10)", "10th GC 3" }, { "Groupement de Bombardement 1", "GB 1" },
			{ "Groupe de Chasse I/12", "GC I/12" }, { "I. Gruppe, 1. Jagddivision", "I./1. JD" }, { "VIII. Gruppe, 1. Jagddivision", "VIII/1.JD" }, { "III./JG 1", "III./JG 1" }, { "Kampfgeschwader 2", "KG 2" },
			{ "6. Fliegerdivision", "6. FD" }, { "No. 11 Group, 2nd Wing", "2/11 Gp." }, { "No. 303 (Polish) Squadron", "303 Sqn." }, { "No. 1 Wing RCAF (2 of 3)", "2/1 Wg." }, { "354th Fighter Group A", "354 FG A" },
			{ "303rd Bomb Group", "303rd BG" }, { "3rd Fighter Aviation Corps, 7th Regiment", "7/3rd FC" }, { "10th Guards Fighter Aviation Division, 7th Regiment", "7/10 GFD" }, { "8th Guards Bohemia Fighter Aviation Division, 2nd Regiment", "2/8 GBFD" },
			{ "29th Fighter Aviation Regiment (3 of 3)", "3/29th FR" }, { "1st Bomber Aviation Division", "1st BD" }, { "1\xC2\xAA Brigata Aerea, 6th Gruppo", "6/1\xC2\xAA BA" },
			{ "Escuadr\xC3\xB3n de Caza N.\xC2\xBA 3", "EC 3" }, { "Flotila 1 V\xC3\xA2n\xC4\x83toare, 2nd Group", "2nd Flot. 1 V\xC3\xA2n\xC4\x83." } };
		for (const auto& [Name, Card] : OnACard)
		{
			const std::string Is = Within(Name, Card.rfind("2nd Flot", 0) == 0 ? 17 : 9);
			Check(Is == Card, Name + " on a narrow card: " + Is + ", not " + Card);
		}
		// (a card half as wide again keeps the words it always had, and a name that fits is never touched)
		Check(Within("354th Fighter Group", 16) == "354th Ftr. Group", "the longer words first: " + Within("354th Fighter Group", 16));
		Check(Within("Groupement de Chasse 3 (4 of 10)", 14) == "GC 3 (4 of 10)", "the whole of it where there is room: " + Within("Groupement de Chasse 3 (4 of 10)", 14));
		Check(Within("Fighting Three and Fighting Six", 30) == "Fighting Three & Fighting Six", "a name without a number has its words shortened");
		Check(Within("Akagi fighter patrol", 9) == "Akagi ...", "and tells most at its start: " + Within("Akagi fighter patrol", 9));
		Check(Within("Home Fleet carrier fighters", 13) == "Home Fleet" && Within("Home Fleet strike wing", 13) == "Home Fleet", "a carrier wing by its fleet: " + Within("Home Fleet carrier fighters", 13));
		Check(Within("Home Fleet strike wing", 22) == "Home Fleet strike wing", "and in full where there is room");
		Check(Within("Home Fleet torpedo planes", 26) == "Home Fleet torpedo planes" && Within("Home Fleet torpedo planes", 16) == "torpedo planes" && Within("Home Fleet dive bombers", 16) == "dive bombers",
			"a strike's parts by what they fly, not whose they are: " + Within("Home Fleet torpedo planes", 16));
		Check(AirHudWords::MapPlace("the waters off the Bonins") == "off the Bonins" && AirHudWords::MapPlace("the Bay of Biscay") == "Bay of Biscay" && AirHudWords::MapPlace("Bremen") == "Bremen"
			&& AirHudWords::MapPlace("Thessaly") == "Thessaly", "the small map's place without its first words");
		Check(AirHudWords::RowName("Home Fleet strike wing") == "Home Fleet bombers" && AirHudWords::RowName("8th Bomb Group") == "8th Bomb Group", "a carrier's bombers on the result card");
		// (the divisions of one great raid, wings of the same number among them: the air tester's Berlin, 26 December 2026)
		{
			std::set<std::string> Cards;
			int Wings = 0;
			for (const char* Of : { "10th Guards", "8th Guards Bohemia", "7th Guards", "5th Guards", "9th Guards Vyazma", "3rd Guards Kaluga", "29th", "30th" })
			{
				for (int K = 1; K <= 8; ++K, ++Wings) Cards.insert(Within(std::string(Of) + " Fighter Aviation Division, " + std::to_string(K) + (K == 1 ? "st" : K == 2 ? "nd" : K == 3 ? "rd" : "th") + " Regiment", 9));
			}
			Check(static_cast<int>(Cards.size()) == Wings, "eight divisions' wings on narrow cards: " + std::to_string(Cards.size()) + " names for " + std::to_string(Wings));
		}
		// No two squadrons of a raid look alike, however narrow the card.
		const std::vector<std::vector<std::string>> Raids = { { "Groupement de Chasse 3", " (%d of 12)", "0" }, { "No. 11 Group", ", %d Wing", "0" }, { "3rd Fighter Aviation Corps", ", %d Regiment", "0" }, { "1\xC2\xAA Brigata Aerea", ", %d Gruppo", "0" },
			{ "1. Jagddivision", "%s. Gruppe, ", "1" }, { "JG 1", "%s./", "1" }, { "Lentorykmentti 1", " (%d of 12)", "0" } };
		static const char* const Roman[] = { "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII" };
		for (const std::vector<std::string>& Raid : Raids)
		{
			for (const size_t Room : { 9u, 12u, 16u, 24u })
			{
				std::set<std::string> Cards;
				for (int K = 1; K <= 12; ++K)
				{
					const std::string Of = Raid[1], Mark = Of.find("%s") != std::string::npos ? "%s" : "%d";
					std::string Part = Of;
					const std::string Ordinal = std::to_string(K) + (K == 1 ? "st" : K == 2 ? "nd" : K == 3 ? "rd" : "th");
					Part.replace(Part.find(Mark), 2, Mark == "%s" ? Roman[K - 1] : Of.rfind(" (", 0) == 0 ? std::to_string(K) : Ordinal);
					Cards.insert(Within(Raid[2] == "1" ? Part + Raid[0] : Raid[0] + Part, Room));
				}
				Check(Cards.size() == 12, Raid[0] + ": " + std::to_string(Cards.size()) + " of 12 cards tell theirs apart in " + std::to_string(Room) + " letters");
			}
		}
	}
	// ---- The after card's long lists of squadrons ----
	{
		using AirHudWords::ShortLists;
		std::vector<std::string> Names = { "German I./JG 2", "I./JG 2", "II./JG 2", "III./JG 2", "Jagdgruppe 1", "1st Fighter Aviation Regiment (1 of 3)", "1st Fighter Aviation Regiment (2 of 3)" };
		for (int K = 1; K <= 7; ++K) Names.push_back("8th Guards Division, " + std::to_string(K) + "th Regiment");
		const auto All = [](int From, int To)
		{
			std::string Out;
			for (int K = From; K <= To; ++K) Out += (K == From ? "" : K == To ? " and " : ", ") + std::string("the 8th Guards Division, ") + std::to_string(K) + "th Regiment";
			return Out;
		};
		Same(ShortLists("The escort: " + All(1, 7) + " came late to the rendezvous and " + All(2, 6) + " missed it.", Names),
			"The escort: the 8th Guards Division, 1th Regiment, the 8th Guards Division, 2th Regiment, the 8th Guards Division, 3th Regiment and 4 more came late to the rendezvous and "
			"the 8th Guards Division, 2th Regiment, the 8th Guards Division, 3th Regiment, the 8th Guards Division, 4th Regiment and 2 more missed it.", "both lists of the escort's line cut short");
		const std::string Four = "The escort: " + All(1, 4) + " came late to the rendezvous.";
		Same(ShortLists(Four, Names), Four, "a list of four stays");
		Same(ShortLists("On the day, well led: III./JG 2, the 1st Fighter Aviation Regiment (2 of 3), I./JG 2, II./JG 2 and the Jagdgruppe 1; ragged: the 1st Fighter Aviation Regiment (1 of 3).", Names),
			"On the day, well led: III./JG 2, the 1st Fighter Aviation Regiment (2 of 3), I./JG 2 and 2 more; ragged: the 1st Fighter Aviation Regiment (1 of 3).", "names with and without the article");
		const std::string Other = "The raid cost you 38 fighters and 45 bombers, and the Germans lost 108 fighters.";
		Same(ShortLists(Other, Names), Other, "a line with no list stays");
		Same(ShortLists(Four, {}), Four, "and with no names known");
	}
	if (Failures) std::printf("%d failures\n", Failures);
	else std::printf("PASS: the plainer air battle screen's words\n");
	return Failures ? 1 : 0;
}
