#include "Battle/AirHudWords.h"

#include <cctype>
#include <cmath>

namespace AirHudWords
{
	namespace
	{
		std::string Capitals(const std::string& Text)
		{
			std::string Out = Text;
			for (char& C : Out) C = static_cast<char>(static_cast<unsigned char>(C) < 128 ? std::toupper(static_cast<unsigned char>(C)) : static_cast<unsigned char>(C));
			return Out;
		}

		bool ForTheSky(const std::string& Kind)
		{
			return Kind == "sky" || Kind == "superiority";
		}

		std::string PercentOf(double Share)
		{
			return std::to_string(static_cast<int>(std::lround(100.0 * std::clamp(Share, 0.0, 1.0)))) + "%";
		}

		/** The squadron as a sentence names it, with the article its own dispatch gives it: "the 303rd Bomb Group". The
		 * enemy's tag has the country word before the name ("American 18th Pursuit Group"), its losses' lines have it
		 * elsewhere ("An American aircraft of the 18th Pursuit Group"). */
		std::string Whom(const Told& T, const std::string& Name)
		{
			const size_t Cut = Name.find(' ');
			for (const std::string& Each : { Name, Cut == std::string::npos ? std::string() : Name.substr(Cut + 1) })
			{
				const size_t At = Each.empty() ? std::string::npos : T.Text.find(Each);
				if (At != std::string::npos) return (At >= 4 && T.Text.compare(At - 3, 3, "he ") == 0 ? "the " : "") + Name;
			}
			return Name;
		}

		/** What several squadrons of a side do, after "3 of your squadrons" or "3 enemy squadrons". */
		struct Kind
		{
			const char* What;
			const char* Do;
		};
		constexpr Kind Kinds[] = {
			{ "contact", "are in a fight" },
			{ "air:scramble", "take off late and climb to meet the raid" },
			{ "air:split", "go for the escort" },
			{ "air:climb", "climb to get above the raid" },
			{ "air:bounce", "dive to the attack" },
			{ "air:spent", "have fought themselves out and turn for home" },
			{ "air:spent:plain", "are out of ammunition and heading home" },
			{ "withdrawn", "have landed" },
			{ "wavering", "are wavering" },
			{ "routing", "break off and head for home" } };
	}

	std::string Aim::Line() const
	{
		return Task.empty() || Time.empty() ? Task + Time : Task + "  \xC2\xB7  " + Time;
	}

	Aim AimAt(const AirFeed::Sky& Board, int MyIndex, bool bColumnTheirs, const std::string& RunLine)
	{
		Aim Out;
		Out.Time = RunLine;
		const std::string Place = Capitals(Board.PlaceName);
		if (ForTheSky(Board.PlaceKind))
		{
			Out.Task = Place.empty() ? "WIN THE SKY" : "WIN THE SKY OVER " + Place;
			return Out;
		}
		const bool bShips = Board.PlaceKind == "harbour" || Board.PlaceKind == "fleet";
		if (MyIndex != 0)
		{
			if (Board.PlaceKind == "ground") Out.Task = bColumnTheirs ? "STOP THE RAID" : "KEEP THE BOMBERS OFF YOUR TROOPS";
			else if (Board.PlaceKind == "fleet") Out.Task = "KEEP THE BOMBERS OFF THE SHIPS";
			else Out.Task = Place.empty() ? "STOP THE RAID" : "STOP THE RAID ON " + Place;
			return Out;
		}
		std::string What = Place.empty() ? "THE TARGET" : Place;
		if (Board.PlaceKind == "ground") What = "THE TROOPS";
		else if (Board.PlaceKind == "harbour") What = Place.empty() ? "THE SHIPS" : "THE SHIPS AT " + Place;
		else if (Board.PlaceKind == "fleet") What = Board.FleetName.empty() ? "THE ENEMY FLEET" : "THE " + Capitals(Board.FleetName);
		Out.Task = "HIT " + What + (bShips ? " AND GET HOME" : " AND BRING THE BOMBERS HOME");
		return Out;
	}

	Standing StandingOf(const AirFeed::Sky& Board, const AirFeed::Top& Head, int MyIndex, const std::string& Theirs, bool bToFall, int ShipsHit, int ShipsSunk, int Won, bool bFalling)
	{
		Standing Out;
		const int Mine = MyIndex == 0 ? Head.LostAtt : Head.LostDef, Their = MyIndex == 0 ? Head.LostDef : Head.LostAtt;
		const bool bSky = ForTheSky(Board.PlaceKind);
		if (Won == 0 || Won == 1)
		{
			Out.Way = Won == MyIndex ? 1 : -1;
			Out.Word = Out.Way > 0 ? "YOU WON" : "YOU LOST";
		}
		else if (Mine + Their == 0 && Head.Worth <= 0.0)
		{
			Out.Word = "NO LOSSES YET";
		}
		else
		{
			// (the rules' own scale: the raid is ahead at a ratio of 1 or more, sim.ts judge)
			const bool bRaidAhead = !(Head.Ratio < 1.0);
			Out.Way = bRaidAhead == (MyIndex == 0) ? 1 : -1;
			Out.Word = Out.Way > 0 ? "AHEAD SO FAR" : "BEHIND SO FAR";
		}
		if (Mine + Their > 0)
		{
			Out.Why = "Aircraft lost: yours " + std::to_string(Mine) + ", " + (Theirs.empty() ? std::string("theirs") : Theirs) + " " + std::to_string(Their);
		}
		auto Add = [&Out](const std::string& Words) { Out.Why += (Out.Why.empty() ? "" : "  \xC2\xB7  ") + Words; };
		if (bSky) return Out;
		if (ShipsHit > 0)
		{
			Add("Ships hit: " + std::to_string(ShipsHit) + (ShipsSunk > 0 ? ", sunk: " + std::to_string(ShipsSunk) : std::string()));
		}
		else if (Head.bCut) Add("The rail line is cut");
		else if (Head.bRuined) Add("A factory is wrecked");
		else if (Head.Worth >= 0.5)
		{
			const int Worth = static_cast<int>(std::lround(Head.Worth));
			Add("The bombs count as " + std::to_string(Worth) + " aircraft");
		}
		else if (bToFall) Add("The bombs are still to fall");
		else if (bFalling) Add(Board.PlaceKind == "harbour" || Board.PlaceKind == "fleet" ? "The attack on the ships is going in" : "The bombs are falling");
		return Out;
	}

	std::string ChanceLine(double Card, double Now)
	{
		return "Your chance now: about " + PercentOf(Now) + (Card >= 0.0 ? " (" + PercentOf(Card) + " at the start)" : std::string());
	}

	std::string LineOf(const Told& T, const std::string& Name)
	{
		if (T.Count <= 1) return T.Text;
		if (T.What == "air:ship-sunk") return std::to_string(T.Count) + (T.bMine ? " enemy ships are sinking or wrecked." : " of your ships are sinking or wrecked.");
		if (Feed::OneSquadrons(T.What))
		{
			// ("6 aircraft of the 303rd Bomb Group go down, 21 parachutes."; "4 of the Shokaku and Zuikaku dive bombers")
			const std::string Who = Whom(T, Name);
			if (Who.empty()) return T.Text;
			const bool bPlural = T.Text.find("ne of " + Who) != std::string::npos;
			const std::string Them = std::to_string(T.Count) + (bPlural ? " of " : " aircraft of ") + Who;
			if (T.What == "air:lost") return Them + " go down" + (T.Chutes == 0 ? "" : T.Chutes == 1 ? ", one parachute" : ", " + std::to_string(T.Chutes) + " parachutes") + ".";
			if (T.What == "air:straggle") return Them + " are damaged and fall behind.";
			if (T.What == "air:fireout") return Them + " have put out their engine fires.";
			return Them + ", damaged, turn for home on their own.";
		}
		const int Squadrons = static_cast<int>(T.Units.size());
		for (const Kind& One : Kinds)
		{
			if (Squadrons > 1 && T.What == One.What) return std::to_string(Squadrons) + (T.bMine ? " of your squadrons " : " enemy squadrons ") + One.Do + ".";
		}
		return T.Text;
	}

	bool Small(const std::string& What)
	{
		return What == "air:straggle" || What == "air:fireout" || What == "air:limped" || What == "air:hold" || What == "withdrawn";
	}

	std::vector<Told> Newest(const std::vector<Told>& All, size_t Most)
	{
		std::vector<Told> Out = All;
		std::stable_sort(Out.begin(), Out.end(), [](const Told& A, const Told& B) { return A.Age > B.Age; });
		while (Out.size() > Most)
		{
			const auto Least = std::find_if(Out.begin(), Out.end(), [](const Told& T) { return Small(T.What); });
			Out.erase(Least != Out.end() ? Least : Out.begin());
		}
		return Out;
	}

	std::string BarSays(const AirFeed::Sky& Board)
	{
		const std::string Kind = Board.PlaceKind;
		const std::string Counts = ForTheSky(Kind) ? "It moves with the aircraft each side has lost."
			: Kind == "harbour" || Kind == "fleet" ? "It moves with the aircraft each side has lost, and with the ships the bombs hit: a carrier or a battleship counts as many aircraft."
			: Kind == "ground" ? "It moves with the aircraft each side has lost, and with what the bombs do to the troops."
			: "It moves with the aircraft each side has lost, and with what the bombs hit: a wrecked factory counts as many aircraft.";
		return "The wide bar is the battle so far: gold is your side, gray is theirs. " + Counts + " The two thin bars fill as each side nears breaking off.";
	}

	double HintShown(double Rested, size_t Letters)
	{
		// (a grown reader takes in some 17 letters a second: twice that long, but never under 4 s nor over 12)
		const double Comes = 0.2, Fades = 0.6, Stays = std::clamp(1.5 + 0.12 * static_cast<double>(Letters), 4.0, 12.0);
		if (!(Rested >= Comes))
		{
			return 0.0;
		}
		return std::clamp((Comes + Stays + Fades - Rested) / Fades, 0.0, 1.0);
	}

	std::string HintOf(const std::string& Action)
	{
		struct Hint
		{
			const char* Action;
			const char* Says;
		};
		static const Hint Hints[] = {
			{ "hold", "The fighters circle where they are until you send them on." },
			{ "breakoff", "The squadron leaves the fight and flies home for good. Bombers that have not bombed yet let their bombs go." },
			{ "low", "Fly low. Guns on the ground hit you half again as often, and fighters above can dive on you." },
			{ "middle", "Fly at the middle height." },
			{ "high", "Fly high. Guns on the ground hit you about half as often, and fighters can dive on what is below. The climb is slow." },
			{ "firstclimb", "All your fighters climb to the highest height, about a minute on the clock. They dive on what they meet." },
			{ "flyon", "Fly on to where the formations meet. Your orders stand." },
			{ "jettison", "The bombers drop their bombs where they are and turn for home. The target is not hit." },
			{ "close", "Your fighters stay beside the bombers and fight only what comes at them." },
			{ "ahead", "Your fighters fly ahead of the bombers and clear the way. The bombers are more alone while they do." },
			{ "hunt", "Your fighters leave the bombers and go after the enemy's fighters." },
			{ "strafe", "Your fighters go down to the road and shoot up the column. Its guns shoot back." },
			{ "breakoffall", "Every squadron turns for home and the battle ends, most often as a defeat. You are asked first." },
			{ "staff", "Your staff fights the rest of this battle for you, and you see the result. You are asked first." },
			{ "ride", "Watch from right behind one aircraft, as in a film. Press it again to come back." },
			{ "lock", "Fly with the squadron's leader. Drag to look all the way round it, scroll to come closer. A click on any aircraft or ship does the same." },
			{ "map", "Show or hide the small map of the sky." },
			{ "speed:0", "Stop the clock. You can look round and give orders while it stands." },
			{ "speed:0.5", "Half pace, for the thick of the fight." },
			{ "speed:1", "The battle's own pace." },
			{ "speed:2", "Twice as fast." },
			{ "speed:4", "Four times as fast, for the long flight." } };
		for (const Hint& One : Hints)
		{
			if (Action == One.Action) return One.Says;
		}
		return std::string();
	}
}
