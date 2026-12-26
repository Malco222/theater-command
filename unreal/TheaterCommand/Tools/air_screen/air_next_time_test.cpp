// One thing to do better next time (Battle/AirNextTime), held one by one: Tools/air_screen/next_time.sh runs it.
//        air_next_time_test                      each lesson, where it is drawn and where it is not
//        air_next_time_test --source <Battle>    the scene's side: every order taken and every dispatch told is entered

#include "Battle/AirNextTime.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

using namespace AirNextTime;

namespace
{
	int Failures = 0;

	void Check(bool bRight, const std::string& What)
	{
		if (bRight) return;
		++Failures;
		std::printf("FAIL %s\n", What.c_str());
	}

	void Says(const std::string& Got, const std::string& Want, const std::string& What)
	{
		Check(Got == Want, What + "\n  says:  " + Got + "\n  wants: " + Want);
	}

	/** An order as AirDesk writes it. */
	std::string Order(const char* Do, const std::vector<int>& Units, const std::string& Rest = std::string())
	{
		std::string Out = std::string("{\"do\":\"") + Do + "\",\"units\":[";
		for (size_t K = 0; K < Units.size(); ++K) Out += (K ? "," : "") + std::to_string(Units[K]);
		return Out + "]" + Rest + "}";
	}

	Day Raid(int Fighters, const char* Level = "DECISIVE DEFEAT")
	{
		Day Out;
		Out.Level = Level;
		for (int K = 1; K <= Fighters; ++K) Out.Fighters.push_back(K);
		Out.FightersFlew = 24 * Fighters;
		Out.Bombers = 100;
		Out.BombersLost = 40;
		return Out;
	}

	Day Defence(int Fighters, const char* Level = "CLOSE DEFEAT")
	{
		Day Out = Raid(Fighters, Level);
		Out.Side = 1;
		Out.Bombers = Out.BombersLost = 0;
		Out.TheirBombers = 100;
		return Out;
	}

	void Lessons()
	{
		const Ledger None;
		// Bombers alone: the raid's card, by the button where the row is on.
		Day Alone = Raid(0);
		Says(Tip(Alone, None), "Your bombers flew without fighters, and such raids are seldom won. Pick a target your fighters can reach too: its card then lists them under COULD JOIN.", "bombers alone");
		Alone.bOffer = true;
		Says(Tip(Alone, None), "Your bombers flew without fighters, and such raids are seldom won. Pick a target your fighters can reach too: its card then offers SEND FIGHTERS TOO.", "bombers alone, the button on");
		Alone.FightersFlew = 24;
		Says(Tip(Alone, None), "", "fighters flew that the tags do not show: nothing is said of them");
		// A day that went well has no lesson; a narrow one has.
		Check(Tip(Raid(0, "DECISIVE VICTORY"), None).empty() && Tip(Raid(0, "HEROIC VICTORY"), None).empty() && Tip(Raid(0, ""), None).empty() && Tip(Raid(0, "OVER"), None).empty(), "no lesson after a victory, nor on a card without a result");
		Check(!Tip(Raid(0, "CLOSE VICTORY"), None).empty() && !Tip(Raid(0, "PYRRHIC VICTORY"), None).empty() && !Tip(Raid(0, "CRUSHING DEFEAT"), None).empty(), "a narrow victory and every defeat have one");
		// An escort left alone, lost all the same: nothing he did.
		Says(Tip(Raid(4), None), "", "an escort left to itself");

		// Three of the enemy's fighters or more to each of his: the numbers are the lesson, whatever he ordered.
		Day Few = Raid(1);
		Few.TheirFighters = 284;
		Ledger Chased;
		Chased.Took(Order("attack", { 1 }, ",\"target\":7"), true);
		Says(Tip(Few, Chased), "284 enemy fighters met your 24. Look for a target with fewer of theirs, or one that more of your own can reach.", "a handful of fighters against hundreds");
		Few.TheirFighters = 71;
		Check(Tip(Few, None).empty(), "under three to one: his orders are looked at as before");

		// Sent away from the bombers: half or more of them, and not those called back.
		Ledger Away;
		Away.Took(Order("attack", { 1 }, ",\"target\":9"), true);
		Says(Tip(Raid(4), Away), "", "one squadron of four sent away");
		Away.Took(Order("air:hunt", { 2 }), true);
		Says(Tip(Raid(4), Away), "You sent 2 of your 4 fighter squadrons away from the bombers. Fighters left beside them save about one lost bomber in four.", "two of four");
		Away.Took(Order("air:escort", { 2 }, ",\"target\":7,\"close\":true"), true);
		Says(Tip(Raid(4), Away), "", "one of the two called back");
		Away.Took(Order("hold", { 1, 2, 3, 4 }), false);
		Says(Tip(Raid(4), Away), "You sent all 4 of your fighter squadrons away from the bombers. Fighters left beside them save about one lost bomber in four.", "all of them");
		Day Unhurt = Raid(4);
		Unhurt.BombersLost = 0;
		Says(Tip(Unhurt, Away), "", "no bomber was lost");
		Ledger One;
		One.Took(Order("move", { 1 }, ",\"x\":1200,\"y\":300"), false);
		Says(Tip(Raid(1), One), "You sent your fighter squadron away from the bombers. Fighters left beside them save about one lost bomber in four.", "his only one");

		// Low: the raider's alone, and only where they were left there.
		Ledger Low;
		Low.Took(Order("air:band", { 1, 2, 3 }, ",\"band\":0"), true);
		Says(Tip(Raid(4), Low), "You took 3 of your 4 fighter squadrons low, where the enemy can dive on them. Keep them as high as the bombers, or higher.", "low");
		Says(Tip(Defence(4), Low), "Your fighters had no order from you. Sent at the enemy's fighters (HUNT, key F), they stop more raids.", "a defender low is no fault of his");
		Low.Took(Order("air:band", { 1, 2, 3 }, ",\"band\":1"), true);
		Says(Tip(Raid(4), Low), "", "up again");

		// High with the fight on; before it, that is the thing to do.
		Ledger Late;
		Late.Took(Order("air:band", { 1, 2 }, ",\"band\":2"), true);
		Says(Tip(Raid(3), Late), "You sent 2 of your 3 fighter squadrons high with the fight already on. A climbing squadron hits a third less hard: send them up before the two sides meet.", "high in the fight");
		Check(Tip(Defence(3), Late) == Tip(Raid(3), Late), "the defender's as the raider's");
		Ledger Early;
		Early.FilmAsked();
		Early.Took(Order("air:band", { 1, 2, 3 }, ",\"band\":2"), false);
		Early.Took(Order("attack", { 1 }, ",\"target\":9"), true);
		Says(Tip(Defence(3), Early), "", "high in time and lost all the same");

		// The film's button passed by.
		Ledger Asked;
		Asked.FilmAsked();
		Says(Tip(Raid(3), Asked), "None of your 3 fighter squadrons struck from above, where a dive hits 50% harder. Press U in the opening film, and they climb first.", "the film's button, no dive");
		Asked.Told("air:bounce", 0, 2);
		Asked.Told("air:bounce", 0, 2);
		Says(Tip(Raid(3), Asked), "Only 1 of your 3 fighter squadrons struck from above, where a dive hits 50% harder. Press U in the opening film, and they climb first.", "one squadron's dives");
		Ledger Under;
		Under.FilmAsked();
		Under.Told("air:bounce", 0, 11);
		Under.Told("air:bounce", 0, 12);
		Under.Told("air:lost", 0, 12);
		Says(Tip(Defence(3), Under), "Their fighters dived on yours twice from above, and yours never on them. Press U in the opening film, and yours climb above them first.", "the defender dived on");
		Under.Told("air:bounce", 0, 12);
		Under.Told("air:bounce", 1, 1);
		Says(Tip(Defence(3), Under), "Their fighters dived on yours 3 times from above, and yours on them only once. Press U in the opening film, and yours climb above them first.", "the defender dived on, once the other way");

		// A defence he only watched.
		Says(Tip(Defence(2), None), "Your fighters had no order from you. Sent at the enemy's fighters (HUNT, key F), they stop more raids.", "a defence without an order");
		Ledger Sent;
		Sent.Took(Order("attack", { 2 }, ",\"target\":9"), true);
		Says(Tip(Defence(2), Sent), "", "a defence with one");
		Day Sky = Defence(2);
		Sky.TheirBombers = 0;
		Says(Tip(Sky, None), "", "a fight for the sky");

		// Handed over, or broken off: his orders are no lesson; bombers without fighters still are.
		for (const char* Do : { "{\"do\":\"dice\"}", "{\"do\":\"withdrawAll\",\"side\":\"att\"}" })
		{
			Ledger Left;
			Left.Took(Order("hold", { 1, 2 }), true);
			Left.Took(Do, true);
			Says(Tip(Raid(2), Left), "", std::string("after ") + Do);
			Check(!Tip(Raid(0), Left).empty(), "bombers alone all the same");
		}
		// Words that are no order of these do nothing.
		Ledger Odd;
		for (const char* Do : { "", "{}", "{\"do\":\"attack\"}", "{\"do\":\"attack\",\"units\":[]}", "{\"do\":\"attack\",\"units\":[x]}", "{\"do\":\"air:strafe\",\"units\":[1,2]}", "{\"do\":\"withdraw\",\"units\":[1,2]}" }) Odd.Took(Do, true);
		Says(Tip(Raid(2), Odd), "", "no order, or none of these");
	}

	/** A raid by night, one that met nobody, and one that got through to little (the air battle tester, 26 December 2026, finds 2 and 3). */
	void Unmet()
	{
		const Ledger None;
		Ledger Asked;
		Asked.FilmAsked();
		Day Night = Raid(0);
		Night.bNight = true;
		Night.bOffer = true;
		Says(Tip(Night, None), "", "a night raid without fighters: none can go along");
		Day Quiet = Raid(0);
		Quiet.bMet = false;
		Quiet.bOffer = true;
		Says(Tip(Quiet, None), "", "bombers alone that no fighter met");
		Day Escort = Raid(8);
		Escort.bMet = false;
		Says(Tip(Escort, Asked), "", "an escort that met nobody is not told to climb");
		Day Defended = Defence(2);
		Defended.bNight = true;
		Says(Tip(Defended, None), "Your fighters had no order from you. Sent at the enemy's fighters (HUNT, key F), they stop more raids.", "the defender's lessons stand");
		const std::string Little = "Your raid got through, but there was little there to hit. A target with more factories gives the same bombs more to do.";
		for (Day* Of : { &Night, &Quiet, &Escort })
		{
			Of->bLittle = true;
			Says(Tip(*Of, Asked), Little, "a raid that got through to little");
		}
		// The day as the card has it.
		AirDesk::Card Card;
		Card.Level = "DECISIVE DEFEAT";
		Card.Stamp = "LITTLE GAINED";
		Card.Bombers[0].Flew = 700;
		const Day Of = DayOf(Card, {}, 0, true, true, false);
		Check(Of.bLittle && Of.bNight && !Of.bMet && Of.Level == "DECISIVE DEFEAT", "the day takes the card's stamp, the night and the meeting");
		Card.Stamp.clear();
		Check(!DayOf(Card, {}, 0, true, false, true).bLittle, "no stamp, no such day");
	}

	/** The one choice a night raid leaves him: red flares that fell wide, bombed on or not (the air battle tester, 26 December 2026). */
	void Flares()
	{
		AirFeed::NightNow Night;
		Night.bGiven = true;
		Night.Fallen.push_back({ false, 0.0, 0.0, 1780.0, 300.0, "poor" });
		Night.Fallen.push_back({ true, 0.0, 0.0, 300.0, 360.0, "good" });
		AirDesk::Card Card;
		Card.Level = "CLOSE DEFEAT";
		Card.Stamp = "LITTLE GAINED";
		Card.Bombers[0].Flew = 900;
		const std::string Wait = "The red flares fell 1.8 km wide, and your bombers aimed at them. On such a night WAIT FOR THE GREEN: the bombs do about twice as much, though more bombers are lost.";
		const std::string Little = "Your raid got through, but there was little there to hit. A target with more factories gives the same bombs more to do.";
		Ledger Red;
		Red.Took("{\"do\":\"air:flares\",\"units\":[1,2],\"wait\":false}", true);
		Says(Tip(DayOf(Card, {}, 0, true, true, true, Night), Ledger()), Wait, "bombed on wide red flares without a word");
		Says(Tip(DayOf(Card, {}, 0, true, true, true, Night), Red), Wait, "told to bomb on them");
		Ledger Green;
		Green.Took("{\"do\":\"air:flares\",\"units\":[1,2],\"wait\":true}", true);
		Says(Tip(DayOf(Card, {}, 0, true, true, true, Night), Green), Little, "he waited: that is no lesson for him");
		Ledger Gave;
		Gave.Took("{\"do\":\"dice\"}", true);
		Says(Tip(DayOf(Card, {}, 0, true, true, true, Night), Gave), Little, "the staff's raid");
		Night.Fallen[0].How = "fair";
		Says(Tip(DayOf(Card, {}, 0, true, true, true, Night), Ledger()), Little, "red flares near enough");
		Night.Fallen[0].How = "poor";
		Says(Tip(DayOf(Card, {}, 1, true, true, true, Night), Ledger()), "", "the defender");
		Card.Level = "VICTORY";
		Says(Tip(DayOf(Card, {}, 0, true, true, true, Night), Ledger()), "", "a raid that went well");
		// (a win the card stamps A VICTORY is one: the lesson is for A NARROW VICTORY, as on land)
		Card.Level = "CLOSE VICTORY";
		Card.Stamp.clear();
		Says(Tip(DayOf(Card, {}, 0, true, true, true, Night, 1.1), Ledger()), Wait, "a narrow win");
		Says(Tip(DayOf(Card, {}, 0, true, true, true, Night, 1.7), Ledger()), "", "a win, by half as much again");
		Says(Tip(DayOf(Card, {}, 0, true, true, true, Night, 0.5), Ledger()), "", "the same, told from the other side");
		Card.Stamp = "LITTLE GAINED";
		Says(Tip(DayOf(Card, {}, 0, true, true, true, Night, 1.7), Green), Little, "a clear win with little gained");
		Card.Level = "CLOSE DEFEAT";
		Card.Stamp.clear();
		Says(Tip(DayOf(Card, {}, 0, true, true, true, Night, 1.7), Ledger()), Wait, "a defeat, however clear");
	}

	std::string Flat(const std::string& Path)
	{
		std::ifstream In(Path);
		std::stringstream Whole;
		Whole << In.rdbuf();
		std::string Out;
		for (const char C : Whole.str())
		{
			if (C == ' ' || C == '\t' || C == '\n' || C == '\r') { if (!Out.empty() && Out.back() != ' ') Out += ' '; }
			else Out += C;
		}
		return Out;
	}

	void Source(const std::string& Battle)
	{
		const std::string Scene = Flat(Battle + "/AirBattle.cpp"), Hud = Flat(Battle + "/AirBattleHud.cpp");
		auto Has = [](const std::string& In, const char* What) { return In.find(What) != std::string::npos; };
		Check(Has(Scene, "if (bTaken) { S.Ledger.Took(AirParts::Narrow(Command), S.Desk.Head().Contact >= 0.0); } if (bQuiet)"), "every order the rules took is entered, the quiet ones too");
		Check(Has(Scene, "S.Desk.Say(E.What, E.Text, E.Side, E.Key); S.Ledger.Told(E.What, E.Side, E.Key);"), "every dispatch told is entered");
		Check(Has(Scene, "S.Card = S.Desk.CardOf(After); TipFor();"), "the line is made with the card");
		Check(Has(Hud, "if (!S.Ledger.Asked() && FirstWordOffered()) { S.Ledger.FilmAsked();"), "the film's button is noted when it is shown");
		Check(Has(Hud, "S.Desk.Board().bNight, S.Desk.Head().Contact >= 0.0, S.Desk.Head().Night, S.Desk.Head().Ratio)"), "the night, the meeting and the margin are the battle's own");
		Check(Has(Hud, "S.NextTime = S.bOrderWords && !S.bReplay ? "), "only with the row flyOrderWords, and never in a recording");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source") Source(Argv[2]);
	else
	{
		Lessons();
		Unmet();
	Flares();
	}
	std::printf("%s\n", Failures == 0 ? "ALL CHECKS PASSED" : "FAILED");
	return Failures == 0 ? 0 : 1;
}
