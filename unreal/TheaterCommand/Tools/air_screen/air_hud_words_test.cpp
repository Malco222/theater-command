// The plainer air battle screen's words (Battle/AirHudWords), held one by one: Tools/air_screen/hud_words.sh runs it with
// the screen's own source, whose buttons it reads for the last check.

#include "Battle/AirHudWords.h"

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
		Same(AimAt(Over("harbour", "Pearl Harbor"), 0, false, "").Line(), "HIT THE SHIPS AT PEARL HARBOR AND GET HOME", "a raid on a harbour");
		Same(AimAt(Over("fleet", "Midway", "Mobile Force"), 0, false, "").Line(), "HIT THE MOBILE FORCE AND GET HOME", "a raid on a fleet");
		Same(AimAt(Over("fleet", "Midway", "Mobile Force"), 1, false, "").Line(), "KEEP THE BOMBERS OFF THE SHIPS", "a fleet defended");
		Same(AimAt(Over("ground", "Caen"), 1, false, "").Line(), "KEEP THE BOMBERS OFF YOUR TROOPS", "troops defended");
		Same(AimAt(Over("superiority", "Kent"), 0, false, "").Line(), "WIN THE SKY OVER KENT", "a fight for the sky");
		Same(AimAt(Over("city", ""), 0, false, "").Line(), "HIT THE TARGET AND BRING THE BOMBERS HOME", "a place without a name");
	}
	// ---- How it stands ----
	{
		using AirHudWords::StandingOf;
		const AirFeed::Sky City = Over("city", "Bremen"), Fleet = Over("fleet", "Midway", "Mobile Force");
		AirHudWords::Standing At = StandingOf(City, Lost(0, 0, 0.0, 1.0), 0, "German", false, 0, 0, -1);
		Same(At.Word, "NO LOSSES YET", "nothing lost yet");
		Check(At.Way == 0, "nobody ahead yet");
		At = StandingOf(City, Lost(16, 1, 0.0, 0.42), 0, "German", true, 0, 0, -1);
		Same(At.Word + ": " + At.Why, "BEHIND SO FAR: Aircraft lost: yours 16, German 1" + Dot + "The bombs are still to fall", "the raid behind, its bombs aboard");
		At = StandingOf(City, Lost(16, 1, 0.0, 0.42), 1, "American", true, 0, 0, -1);
		Same(At.Word + ": " + At.Why, "AHEAD SO FAR: Aircraft lost: yours 1, American 16" + Dot + "The bombs are still to fall", "the same to the defender");
		// (Midway: fewer enemy aircraft down than his, and ahead by the carriers alone. The ships are said)
		At = StandingOf(Fleet, Lost(25, 6, 80.0, 2.7), 0, "Japanese", false, 4, 3, -1);
		Same(At.Word + ": " + At.Why, "AHEAD SO FAR: Aircraft lost: yours 25, Japanese 6" + Dot + "Ships hit: 4, sunk: 3", "ahead by the ships");
		// (what the bombs did still to be seen: said so, and no more)
		At = StandingOf(Fleet, Lost(25, 6, 0.0, 0.46), 0, "Japanese", false, 0, 0, -1, true);
		Same(At.Word + ": " + At.Why, "BEHIND SO FAR: Aircraft lost: yours 25, Japanese 6" + Dot + "The attack on the ships is going in", "the torpedoes on their way");
		At = StandingOf(Fleet, Lost(25, 6, 27.0, 1.2), 0, "Japanese", false, 1, 1, -1, true);
		Same(At.Word + ": " + At.Why, "AHEAD SO FAR: Aircraft lost: yours 25, Japanese 6" + Dot + "Ships hit: 1, sunk: 1", "the first of them down");
		At = StandingOf(City, Lost(16, 1, 0.0, 0.42), 0, "German", false, 0, 0, -1, true);
		Same(At.Word + ": " + At.Why, "BEHIND SO FAR: Aircraft lost: yours 16, German 1" + Dot + "The bombs are falling", "the bombs on their way down");
		At = StandingOf(City, Lost(9, 7, 0.0, 0.8), 0, "German", false, 0, 0, 1);
		Check(At.Word == "YOU LOST" && At.Way == -1, "the raid lost");
		At = StandingOf(City, Lost(9, 7, 0.0, 0.8), 1, "American", false, 0, 0, 1);
		Check(At.Word == "YOU WON" && At.Way == 1, "the defence won");
		Same(AirHudWords::ChanceLine(0.56, 0.274), "Your chance now: about 27% (56% at the start)", "the chance");
		Same(AirHudWords::ChanceLine(-1.0, 0.274), "Your chance now: about 27%", "the chance without a card");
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
	if (Failures) std::printf("%d failures\n", Failures);
	else std::printf("PASS: the plainer air battle screen's words\n");
	return Failures ? 1 : 0;
}
