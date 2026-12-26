#pragma once

#include "Battle/AirFeed.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>
#include <vector>

/**
 * The plainer air battle screen's words (release 2, the row `flyClearHud`; Brian, 24 December 2026 12:37Z: "making sure
 * the gameplay during the battles is easy and fun"), plain C++ (AirBattleScreen draws them), as Battle/LandHudWords is
 * the land screen's: the one line that says what wins the raid, how it stands in one more, the chance in plain words,
 * the dispatches gathered so that nine bombers lost in ten seconds are one line and not nine, and what each button does,
 * for the pointer over it. Words only: nothing in the fight reads them. Tools/air_screen/hud_words.sh is their cloud test.
 */
namespace AirHudWords
{
	/** What the player has to do to win, one line in capitals. */
	struct Aim
	{
		/** The task ("HIT BREMEN AND BRING THE BOMBERS HOME"). */
		std::string Task;
		/** The raid's countdown as the desk has it ("OVER THE TARGET IN 4:12"); empty where there is none. */
		std::string Time;
		/** The task and the countdown as the screen writes them, with the kit's dot between. */
		std::string Line() const;
	};

	/** How far a raid is: still to bomb, its bombs gone, or every bomber turned back without bombing; Over: it is on its way
	 * home and so are all of his own fighters who met it. A fight for the sky has two of them: TurnedBack, the raid's fighters
	 * are leaving and his are still up; Over, nobody is left to fight and all of his are going home. */
	enum class Stage { Coming, Bombed, TurnedBack, Over };

	/** A fight for the sky, by the kind of its place: fighters against fighters, with or without bombers for the airfields. */
	bool ForTheSky(const std::string& PlaceKind);

	/** The player's aim: MyIndex 0 flies the raid, 1 meets it. RunLine: the raid's countdown in his side's words (AirDesk::Words'
	 * RunLine or TheirLine). bColumnTheirs: a raid on troops, and the column the enemy's. At: on its way home a raid has an
	 * aim of its own (the air battle tester, 26 December 2026, read STOP THE RAID ON KENT for a third of a battle in which
	 * every bomb had fallen). */
	Aim AimAt(const AirFeed::Sky& Board, int MyIndex, bool bColumnTheirs, const std::string& RunLine, Stage At = Stage::Coming);

	/** How it stands, as the rules weigh it (src/battle/air/sim.ts judge: aircraft for aircraft, and what the bombs did). */
	struct Standing
	{
		/** "AHEAD SO FAR", "BEHIND SO FAR", "NO LOSSES YET"; "SO FAR" alone while a raid's bombs are still to count; without "so far" once nobody fights; how the battle ended once it is over. */
		std::string Word;
		/** "Aircraft lost: yours 16, German 1 · the bombs are still to fall". */
		std::string Why;
		/** 1 ahead, -1 behind, 0 neither. */
		int Way = 0;
	};
	/** Theirs: the enemy's country word. bToFall: the raid's bombs are still aboard. ShipsHit, ShipsSunk: of the fleet under
	 * attack, as the battle shown has them. Won: the side the end names (0 the raid's, 1 the defence's, -1 not over).
	 * bFalling: what the bombs did is still to be seen (AirDesk::Desk::StillFalling). ShipsAblaze: those of ShipsSunk that burn
	 * out afloat (AirDesk::Desk::ShipsAblaze): "Ships hit: 4, sunk: 2, ablaze: 1", for the picture shows such a ship upright
	 * under her fires and never going down. MyChance: the rules' forecast for him as the screen shows it (under 0: none), which
	 * the word never goes against. bGone: every bomb of the raid has fallen or been brought home (AimAt's Bombed and after).
	 * bDone: nobody is left to fight (Stage::Over): "AHEAD", "BEHIND" and "NO LOSSES", for nothing more is to come. */
	Standing StandingOf(const AirFeed::Sky& Board, const AirFeed::Top& Head, int MyIndex, const std::string& Theirs, bool bToFall, int ShipsHit, int ShipsSunk, int Won,
		bool bFalling = false, int ShipsAblaze = 0, double MyChance = -1.0, bool bGone = false, bool bDone = false);

	/**
	 * A line of the after card with its long lists of squadrons cut short: "the A, the B, the C and 8 more came late to the
	 * rendezvous". Names: the squadrons as the battle calls them; a list is told by them, for a name may hold a comma of its
	 * own ("10th Guards Fighter Aviation Division, 4th Regiment"). A list of up to Most + 1 stays whole. (A Soviet raid of 2,450
	 * aircraft on Berlin wrote seventeen lines of names, and the card ran off the screen with its CONTINUE button.)
	 * In the header, for AirDesk.cpp calls it, and the many tests that link AirDesk.cpp leave AirHudWords.cpp out.
	 */
	inline std::string ShortLists(const std::string& Line, const std::vector<std::string>& Names, int Most = 3)
	{
		struct Span
		{
			size_t From = 0, To = 0;
		};
		// (each squadron named in the line, "the" with it: at each place the longest name that stands there)
		std::vector<Span> Named;
		const auto Letter = [&Line](size_t At) { return At < Line.size() && std::isalnum(static_cast<unsigned char>(Line[At])) != 0; };
		for (size_t At = 0; At < Line.size();)
		{
			size_t Long = 0;
			if (At == 0 || !Letter(At - 1))
			{
				const size_t Word = Line.compare(At, 4, "the ") == 0 ? 4 : 0;
				for (const std::string& Name : Names)
				{
					if (Name.size() + Word > Long && !Name.empty() && Line.compare(At + Word, Name.size(), Name) == 0 && !Letter(At + Word + Name.size())) Long = Name.size() + Word;
				}
			}
			if (Long > 0) Named.push_back({ At, At + Long });
			At += std::max<size_t>(1, Long);
		}
		// (and each run of them with nothing but a comma or an "and" between)
		std::string Out;
		size_t Told = 0;
		for (size_t K = 0; K < Named.size();)
		{
			size_t End = K + 1;
			while (End < Named.size())
			{
				const std::string Between = Line.substr(Named[End - 1].To, Named[End].From - Named[End - 1].To);
				if (Between != ", " && Between != " and ") break;
				++End;
			}
			const size_t Run = End - K, Kept = static_cast<size_t>(std::max(1, Most));
			if (Run > Kept + 1)
			{
				Out += Line.substr(Told, Named[K + Kept - 1].To - Told) + " and " + std::to_string(Run - Kept) + " more";
				Told = Named[End - 1].To;
			}
			K = End;
		}
		return Out + Line.substr(Told);
	}

	/** "Your chance now: about 27% (56% before takeoff)", "Your chance now: almost none"; Card under 0 where the raid had no card;
	 * bTight, for a small window: "Chance: almost none". */
	std::string ChanceLine(double Card, double Now, bool bTight = false);
	/** The clock's own fast run as a notice, no button: "Running fast until the fighters meet" for its tag "×10 UNTIL THE
	 * FORMATIONS MEET"; any other tag as it is. */
	std::string FastSays(const std::string& Tag);
	/** The result card's verdict in the land battle's words: "A NARROW VICTORY", "A VICTORY", "A DECISIVE DEFEAT". Level in
	 * capitals ("CLOSE VICTORY"); Ratio, the rules' own measure at the end (AirFeed::Top::Ratio). */
	std::string Verdict(const std::string& Level, double Ratio);

	/** One dispatch, or several of a kind gathered into one line. */
	struct Told
	{
		std::string What;
		/** The latest's own words. */
		std::string Text;
		int Side = -1, Unit = -1;
		bool bMine = false;
		/** How many were said, of how many squadrons, and the parachutes counted in them. */
		int Count = 1, Chutes = 0;
		std::vector<int> Units;
		/** Of ships going down, those known by name: "battleship Idaho". */
		std::vector<std::string> Ships;
		/** Real seconds since the first and since the latest of them. */
		double Since = 0.0, Age = 0.0;
	};

	/**
	 * The dispatches gathered as they come: a loss, a straggler or a fire out joins the line of the same squadron's, and
	 * news of a kind from another squadron of the same side the line of that kind, while that line is no older than
	 * Together. In the header alone, so that the desk (Battle/AirDesk), which keeps one, needs no more than it did.
	 */
	class Feed
	{
	public:
		/** Real seconds in which several are told as one, how long a line stays up whole, and how long it then fades. */
		static constexpr double Together = 7.0, Stays = 10.0, Fades = 3.0;

		static bool OneSquadrons(const std::string& What) { return What == "air:lost" || What == "air:straggle" || What == "air:fireout" || What == "air:limped"; }
		static bool Gathers(const std::string& What)
		{
			return OneSquadrons(What) || What == "contact" || What == "air:scramble" || What == "air:split" || What == "air:climb" || What == "air:bounce" || What == "air:spent"
				|| What == "air:spent:plain" || What == "withdrawn" || What == "wavering" || What == "routing" || What == "air:ship-sunk" || What == "air:back" || What == "air:next"
				|| What == "air:engage" || What.rfind("air:day:", 0) == 0 || What.rfind("air:hold:", 0) == 0;
		}
		/**
		 * The day's news of one squadron (src/battle/air/day.ts, all of them "air:day") by what it says, so that the same
		 * from several is one line: over the Ruhr five fighter wings were "late at the rendezvous: the bombers fly on alone
		 * for now" within a second, four lines of three rows each. A line that is no squadron's (the weather) keeps its name.
		 */
		static std::string DayKind(const std::string& Text)
		{
			static constexpr const char* Says[][2] = {
				{ " late at the rendezvous", "late" }, { " missed the rendezvous", "missed" }, { " after the bombers at full throttle", "after" },
				{ " caught up with ", "met" }, { " found the bomber stream", "found" }, { " sent after a feint", "feint" }, { " from chasing a feint", "back" },
				{ " still on the ground: ", "ground" }, { " orbiting ", "orbit" }, { " vector at last", "vector" }, { " well led today", "led" },
				{ " piecemeal today", "ragged" }, { ", well placed by ", "placed" }, { " a loose formation today", "loose" } };
			for (const auto& One : Says)
			{
				if (Text.find(One[0]) != std::string::npos) return std::string("air:day:") + One[1];
			}
			return "air:day";
		}
		/** Whether a dive told a moment ago names this squadron already: "The German I. Gruppe dives on No. 9 Group from
		 * above" says that both are in a fight, and two lines more said it again. */
		bool DiveTold(const std::string& Text, int Unit) const
		{
			const size_t Verb = std::min(Text.find(" is in a fight"), Text.find(" are in a fight"));
			if (Verb == std::string::npos || Verb < 2) return false;
			for (const Told& Was : Kept)
			{
				if (Was.What != "air:bounce" || Was.Since > Together) continue;
				if (std::find(Was.Units.begin(), Was.Units.end(), Unit) != Was.Units.end()) return true;
				// (its first letter aside: "The Home Fleet's fighters" opens a line and stands small inside one)
				if (Was.Text.find(Text.substr(1, Verb - 1) + " from above") != std::string::npos) return true;
			}
			return false;
		}
		/** The ship a dispatch of one going down knows by name: "battleship Idaho" of "The battleship Idaho blows up."
		 * (src/battle/air/ships.ts sinkLine); empty for "An American destroyer breaks in two.". */
		static std::string ShipIn(const std::string& Text)
		{
			if (Text.rfind("The ", 0) != 0) return std::string();
			size_t End = std::string::npos;
			for (const char* Verb : { " settles ", " goes down", " rolls over", " blows up", " is ablaze ", " breaks in two" }) End = std::min(End, Text.find(Verb));
			return End == std::string::npos ? std::string() : Text.substr(4, End - 4);
		}
		static int ChutesIn(const std::string& Text)
		{
			if (Text.find("one parachute") != std::string::npos) return 1;
			const size_t At = Text.find(" parachutes");
			if (At == std::string::npos) return 0;
			size_t From = At;
			while (From > 0 && Text[From - 1] >= '0' && Text[From - 1] <= '9') --From;
			return From == At ? 0 : std::atoi(Text.substr(From, At - From).c_str());
		}

		void Say(const std::string& Of, const std::string& Text, int Side, int Unit, bool bMine)
		{
			if (Text.empty() || (Of == "contact" && DiveTold(Text, Unit))) return;
			// (the guns that fall silent for their own fighters, box by box: "The guns of Lorraine hold their fire as ...")
			const std::string What = Of == "air:day" ? DayKind(Text) : Of != "air:hold" ? Of : Text.find(" hold their fire as ") != std::string::npos ? "air:hold:shut" : "air:hold:open";
			const int Out = What == "air:lost" ? ChutesIn(Text) : 0;
			const std::string Ship = What == "air:ship-sunk" ? ShipIn(Text) : std::string();
			for (Told& Was : Kept)
			{
				if (Was.What != What || Was.Side != Side || Was.Since > Together) continue;
				const bool bSame = Gathers(What) ? !OneSquadrons(What) || Was.Unit == Unit : Was.Text == Text;
				if (!bSame) continue;
				const bool bKnown = std::find(Was.Units.begin(), Was.Units.end(), Unit) != Was.Units.end();
				// (the same squadron's same news again, "is in a fight", is no news)
				if (Gathers(What) && !OneSquadrons(What) && What != "air:ship-sunk" && bKnown) return;
				if (!Gathers(What)) return;
				Was.Text = Text;
				Was.Unit = Unit;
				Was.Count += 1;
				Was.Chutes += Out;
				Was.Age = 0.0;
				if (!bKnown) Was.Units.push_back(Unit);
				if (!Ship.empty()) Was.Ships.push_back(Ship);
				return;
			}
			Told T;
			T.What = What;
			T.Text = Text;
			T.Side = Side;
			T.Unit = Unit;
			T.bMine = bMine;
			T.Chutes = Out;
			T.Units.push_back(Unit);
			if (!Ship.empty()) T.Ships.push_back(Ship);
			Kept.push_back(T);
			if (Kept.size() > 24) Kept.erase(Kept.begin());
		}
		/** Real seconds on; the lines that have faded go. */
		void Step(double Real)
		{
			for (Told& T : Kept)
			{
				T.Since += Real;
				T.Age += Real;
			}
			Kept.erase(std::remove_if(Kept.begin(), Kept.end(), [](const Told& T) { return T.Age >= Stays + Fades; }), Kept.end());
		}
		/** Oldest first. */
		const std::vector<Told>& Lines() const { return Kept; }

	private:
		std::vector<Told> Kept;
	};

	/**
	 * The raid turning from one side to the other, told once as it turns, for the bar over the field says that it moved and
	 * not why (at Midway the raiders had lost 25 aircraft for 6 when the bombs on the carriers turned it whole). Way is
	 * his side's: 1 ahead, -1 behind, 0 while nothing has been decided; it turns only once the rules' ratio is clear of
	 * level, so that an even fight does not say it over and over. In the header alone, as Feed is.
	 */
	class Swing
	{
	public:
		/** The view's ratio (1 level, over it the raid ahead), what the bombs did, all aircraft lost; empty: no news. */
		std::string Read(double Ratio, double Worth, int Lost, int MyIndex)
		{
			const bool bByBombs = Worth > WorthWas + 0.5;
			WorthWas = Worth;
			const int Raid = Lost <= 0 && Worth <= 0.0 ? 0 : Ratio >= 1.15 ? 1 : Ratio <= 0.87 ? -1 : 0;
			const int Now = MyIndex == 0 ? Raid : -Raid;
			if (Now == 0 || Now == WayNow) return std::string();
			const bool bNews = WayNow != 0;
			WayNow = Now;
			if (!bNews) return std::string();
			if (bByBombs) return Now > 0 ? "The bombs have struck home: you are ahead now." : "The bombs have struck home: you are behind now.";
			return Now > 0 ? "The losses have turned your way: you are ahead now." : "The losses have turned against you: you are behind now.";
		}
		int Way() const { return WayNow; }

	private:
		int WayNow = 0;
		double WorthWas = 0.0;
	};

	/** A gathered line's words: one alone as the battle said it, several in one sentence of their own. Name: the squadron's
	 * as its tag has it. */
	std::string LineOf(const Told& T, const std::string& Name);
	/** Whether a line gives way first where there are more than the screen has room for (stragglers, fires out). */
	bool Small(const std::string& What);
	/** The lines to show, oldest first, Most at the most: the small news goes first, then the oldest. */
	std::vector<Told> Newest(const std::vector<Told>& All, size_t Most);

	/** What the wide bar and the two thin ones at the top say, for the pointer over them. */
	std::string BarSays(const AirFeed::Sky& Board);

	/** One of a squadron's shorter names. bCode: its formation by its letters ("GC 3"), not by its words. */
	struct ShortName
	{
		std::string Text;
		bool bCode = false;
	};
	/**
	 * A squadron's name made shorter step by step, for a card or a plate that has no room for it: the first that fits is
	 * the one to write. First its longer words shortened ("354TH FTR. GP."), then, where it has a number, what tells it
	 * from its neighbors put first and its formation down to its letters: "Groupement de Chasse 3 (4 of 10)" ends as "4th
	 * GC 3", "II. Gruppe, 1. Jagddivision" as "II./1. JD", "No. 11 Group, 2nd Wing" as "2/11 Gp.". A name without a
	 * number ("Akagi fighter patrol") tells most at its start: it has the first steps alone, and is cut from its end. (The
	 * MacBook Air's pictures of 25 December 2026: eleven French squadrons, and every card read "GP.EME...".)
	 */
	std::vector<ShortName> ShorterNames(const std::string& Name);

	/** A battle's place as the small map writes it at its target: "off the Bonins" for "the waters off the Bonins", which ran
	 * out of the map as "THE WATERS OFF THE BO...", and no "the" before any other. */
	std::string MapPlace(const std::string& Place);

	/** A group's name on the result card: a carrier's "strike wing" were torpedo planes and dive bombers all battle long, so
	 * the row that counts them all says bombers ("Home Fleet bombers: lost 5 of the 144 that flew"). */
	std::string RowName(const std::string& Name);

	/**
	 * What a button of the air battle's screen does, by its action word, in a sentence or two; empty for one that needs
	 * none. bNight: his raid by night; bBombs: bombers of his in hand by day, over a target on land. Both say what a height
	 * does to the bombs.
	 */
	std::string HintOf(const std::string& Action, bool bNight = false, bool bBombs = false);

	/** (the row flyOrderWords) What an order does to his fighters and the battle, on his side of it: what it brings and what
	 * it costs, as 392 test raids for each order had it (25 December 2026); empty where HintOf's sentence says it. */
	std::string OrderSays(const std::string& Action, bool bDefends);
	/** Real seconds the sentence of an order just given stands over the orders. */
	constexpr double OrderStands = 7.0;

	/** How plainly a sentence of so many letters under the pointer still shows, 1 to 0, Rested seconds after the pointer last
	 * moved: it comes once the pointer rests on something, stays long enough to be read twice, and goes until it moves again.
	 * (The Mac's film of 24 December: "303rd Bomb Group ... Click to watch it" stood over the picture for as long as the
	 * mouse lay there, the whole battle long.) */
	double HintShown(double Rested, size_t Letters);
}
