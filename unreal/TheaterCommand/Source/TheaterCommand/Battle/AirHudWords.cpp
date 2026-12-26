#include "Battle/AirHudWords.h"

#include <algorithm>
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

		std::vector<std::string> WordsOf(const std::string& Text)
		{
			std::vector<std::string> Out;
			std::string Now;
			for (const char C : Text + " ")
			{
				if (C != ' ') Now += C;
				else if (!Now.empty()) { Out.push_back(Now); Now.clear(); }
			}
			return Out;
		}

		/** Each whole word that is From (its case aside, a comma after it kept) turned to To; dropped where To is empty. */
		std::string Turned(const std::string& Text, const std::string& From, const std::string& To)
		{
			std::string Out;
			for (const std::string& Word : WordsOf(Text))
			{
				const bool bComma = Word.back() == ',';
				const bool bIt = Capitals(bComma ? Word.substr(0, Word.size() - 1) : Word) == From;
				const std::string Now = bIt ? (To.empty() ? To : To + (bComma ? "," : "")) : Word;
				if (!Now.empty()) Out += (Out.empty() ? "" : " ") + Now;
			}
			return Out;
		}

		bool HasDigit(const std::string& Text)
		{
			return std::any_of(Text.begin(), Text.end(), [](char C) { return C >= '0' && C <= '9'; });
		}

		/** A word that tells which one it is and stays whole: a number ("3", "354th", "1.", "I/12"), a Roman one, a letter ("A"). */
		bool Numbers(const std::string& Word)
		{
			if (HasDigit(Word) || Word.find('/') != std::string::npos) return true;
			const std::string Bare = Word.back() == '.' ? Word.substr(0, Word.size() - 1) : Word;
			return !Bare.empty() && (Bare.find_first_not_of("IVX") == std::string::npos || (Bare.size() == 1 && Bare[0] >= 'A' && Bare[0] <= 'Z'));
		}

		/** The first letters of a word, so many, an accented one whole. */
		std::string FirstOf(const std::string& Word, int Letters)
		{
			size_t At = 0;
			for (; Letters > 0 && At < Word.size(); --Letters)
			{
				++At;
				while (At < Word.size() && (static_cast<unsigned char>(Word[At]) & 0xC0) == 0x80) ++At;
			}
			return Word.substr(0, At);
		}

		/** A formation down to its number and its letters: "GC 3", "354th FG A", "1. JD", "11 Gp.". */
		std::string CodeOf(const std::string& Name)
		{
			// (words that tell nothing here, and the one-word names whose letters their own air force wrote)
			static const char* const Idle[] = { "NO.", "N.\xC2\xBA", "DE", "DI", "OF", "THE", "AVIATION" };
			static const char* const Known[][2] = { { "GROUP", "Gp." }, { "WING", "Wg." }, { "SQUADRON", "Sqn." }, { "JAGDGESCHWADER", "JG" }, { "KAMPFGESCHWADER", "KG" }, { "JAGDDIVISION", "JD" },
				{ "FLIEGERDIVISION", "FD" }, { "JAGDGRUPPE", "JGr." }, { "KAMPFGRUPPE", "KGr." }, { "JAGDVERBAND", "JV" }, { "KAMPFVERBAND", "KV" }, { "LENTOLAIVUE", "LLv" }, { "LENTORYKMENTTI", "LeR" } };
			std::string Out;
			std::vector<std::string> Run;
			auto Add = [&Out](const std::string& Word) { Out += (Out.empty() ? "" : " ") + Word; };
			auto Close = [&]()
			{
				if (Run.size() == 1)
				{
					std::string Short = FirstOf(Run[0], 4);
					if (Short.size() < Run[0].size()) Short += ".";
					for (const auto& One : Known)
					{
						if (Capitals(Run[0]) == One[0]) Short = One[1];
					}
					Add(Short);
				}
				else if (!Run.empty())
				{
					std::string Letters;
					for (const std::string& Word : Run) Letters += FirstOf(Word, 1);
					Add(Letters);
				}
				Run.clear();
			};
			for (const std::string& Word : WordsOf(Name))
			{
				// (the air force's own tag, "RAAF", and a country in brackets: his own squadrons all have it)
				const bool bForce = Word.size() >= 3 && Word.compare(Word.size() - 2, 2, "AF") == 0;
				if (Numbers(Word))
				{
					Close();
					Add(Word);
				}
				else if (!bForce && Word.front() != '(' && std::none_of(std::begin(Idle), std::end(Idle), [&](const char* Each) { return Capitals(Word) == Each; }))
				{
					Run.push_back(Word);
				}
			}
			Close();
			return Out;
		}

		/** "4" as "4th". */
		std::string Placed(int K)
		{
			const int Tens = K % 100, Ones = K % 10;
			return std::to_string(K) + (Tens >= 11 && Tens <= 13 ? "th" : Ones == 1 ? "st" : Ones == 2 ? "nd" : Ones == 3 ? "rd" : "th");
		}

		/** "354th FG A" as "354 FG A". */
		std::string Unplaced(const std::string& Code)
		{
			std::string Out;
			for (const std::string& Word : WordsOf(Code))
			{
				const int K = std::atoi(Word.c_str());
				Out += (Out.empty() ? "" : " ") + (K > 0 && Word == Placed(K) ? std::to_string(K) : Word);
			}
			return Out;
		}

		std::string PercentOf(double Share)
		{
			return std::to_string(static_cast<int>(std::lround(100.0 * std::clamp(Share, 0.0, 1.0)))) + "%";
		}

		/** A chance as a player says it: "about 27%", and in words where a figure would claim to be sure ("about 0%"). */
		std::string ChanceOf(double Share)
		{
			const long Of = std::lround(100.0 * std::clamp(Share, 0.0, 1.0));
			return Of <= 1 ? "almost none" : Of >= 99 ? "almost certain" : "about " + PercentOf(Share);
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
			{ "routing", "break off and head for home" },
			{ "air:back", "go back to the bombers" },
			{ "air:next", "turn on the next of the raiders" },
			{ "air:engage", "have broken away from the bombers to take on the attackers" },
			{ "air:hold:shut", "are left to the fighters while the guns below hold their fire" },
			{ "air:hold:open", "come under fire from the guns again" },
			{ "air:day:late", "are late at the rendezvous: the bombers fly on alone for now" },
			{ "air:day:missed", "have missed the rendezvous: the bombers go on without them" },
			{ "air:day:after", "set out after the bombers at full throttle" },
			{ "air:day:met", "have caught up with the bombers" },
			{ "air:day:found", "have found the bomber stream at last and race after it" },
			{ "air:day:feint", "have been sent after a feint and are far from the raid" },
			{ "air:day:back", "turn for the raid at last, back from chasing a feint" },
			{ "air:day:ground", "are still on the ground: their controllers have not placed the raid yet" },
			{ "air:day:orbit", "are circling, waiting for word of where the raid is" },
			{ "air:day:vector", "know at last where the raid is and turn for it" },
			{ "air:day:led", "are well led today: their attacks go in hard and together" },
			{ "air:day:ragged", "go in piecemeal today: their leaders cannot hold them together" },
			{ "air:day:placed", "are well placed by their controllers and come in on the raid in strength" },
			{ "air:day:loose", "fly loose formations today: their gunners cannot cover each other" } };
	}

	std::string Aim::Line() const
	{
		return Task.empty() || Time.empty() ? Task + Time : Task + "  \xC2\xB7  " + Time;
	}

	bool ForTheSky(const std::string& PlaceKind)
	{
		return PlaceKind == "sky" || PlaceKind == "superiority";
	}

	Aim AimAt(const AirFeed::Sky& Board, int MyIndex, bool bColumnTheirs, const std::string& RunLine, Stage At)
	{
		Aim Out;
		Out.Time = RunLine;
		// (a fight for the sky goes on whatever its bombers have done; bombers alone against the airfields are a raid)
		if (At != Stage::Coming && (!ForTheSky(Board.PlaceKind) || Board.bFieldsAlone))
		{
			const bool bShipsHit = Board.PlaceKind == "harbour" || Board.PlaceKind == "fleet";
			if (MyIndex == 0) Out.Task = bShipsHit ? "BRING YOUR AIRCRAFT HOME" : "BRING THE BOMBERS HOME";
			else if (At == Stage::Over) Out.Task = "THE RAID IS OVER: YOUR FIGHTERS ARE GOING HOME";
			else Out.Task = At == Stage::TurnedBack ? "THE RAID IS STOPPED: MAKE THEM PAY ON THE WAY HOME" : "MAKE THEM PAY ON THEIR WAY HOME";
			return Out;
		}
		const std::string Place = Capitals(Board.PlaceSaid());
		if (ForTheSky(Board.PlaceKind) && Board.bFieldsAlone)
		{
			// (bombers alone: they go for the airfields, and no sky is won without a fighter in it)
			Out.Task = MyIndex != 0 ? "KEEP THE BOMBERS OFF YOUR AIRFIELDS" : (Place.empty() ? "HIT THE AIRFIELDS" : "HIT THE AIRFIELDS OF " + Place) + " AND GET HOME";
			return Out;
		}
		if (ForTheSky(Board.PlaceKind))
		{
			// (nobody left to win it from, or nobody of his left to win it: the aim stood there all the way home)
			if (At == Stage::Over) Out.Task = "THE FIGHT IS OVER: YOUR FIGHTERS ARE GOING HOME";
			else if (At == Stage::TurnedBack && MyIndex != 0) Out.Task = "THE ENEMY IS TURNING FOR HOME";
			else Out.Task = Place.empty() ? "WIN THE SKY" : "WIN THE SKY OVER " + Place;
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
		else if (Board.PlaceKind == "fleet") What = Board.FleetName.empty() ? "THE ENEMY FLEET" : (Board.FleetName.rfind("Force ", 0) == 0 ? "" : "THE ") + Capitals(Board.FleetName);
		Out.Task = "HIT " + What + (bShips ? " AND GET HOME" : " AND BRING THE BOMBERS HOME");
		return Out;
	}

	Standing StandingOf(const AirFeed::Sky& Board, const AirFeed::Top& Head, int MyIndex, const std::string& Theirs, bool bToFall, int ShipsHit, int ShipsSunk, int Won, bool bFalling,
		int ShipsAblaze, double MyChance, bool bGone, bool bDone)
	{
		Standing Out;
		const int Mine = MyIndex == 0 ? Head.LostAtt : Head.LostDef, Their = MyIndex == 0 ? Head.LostDef : Head.LostAtt;
		// (a fight for the sky with bombers in it counts what they do to the airfields: only without them is it aircraft alone)
		const bool bSky = ForTheSky(Board.PlaceKind) && !Board.bFields, bShips = Board.PlaceKind == "harbour" || Board.PlaceKind == "fleet";
		// (a defender has no countdown of the raid's to go by: its bombs are to come until the rules have counted some, or
		// the raid has turned for home)
		const bool bToCome = bToFall || bFalling || (MyIndex != 0 && !Head.bWinding && !bGone);
		if (Won == 0 || Won == 1)
		{
			Out.Way = Won == MyIndex ? 1 : -1;
			Out.Word = Out.Way > 0 ? "YOU WON" : "YOU LOST";
		}
		else if (Mine + Their == 0 && Head.Worth <= 0.0)
		{
			Out.Word = bDone ? "NO LOSSES" : "NO LOSSES YET";
		}
		else if (!bSky && bToCome && Head.Worth <= 0.0 && ShipsHit <= 0 && !Head.bCut && !Head.bRuined)
		{
			// (the bombs still aboard or in the air, none counted yet: the rules' scale has only the aircraft lost on it, and a
			// raid loses aircraft on its way in whatever its bombs go on to do. Over Oahu that read BEHIND SO FAR for 196
			// battle seconds, thirteen minutes at x1, beside "Your chance now: about 100%", and AHEAD SO FAR to a defender
			// about to lose his ships. No verdict where there is none yet: the losses, and that the bombs are still to come.)
			Out.Word = "SO FAR";
		}
		else
		{
			// (the rules' own scale: the raid is ahead at a ratio of 1 or more, sim.ts judge)
			const bool bRaidAhead = !(Head.Ratio < 1.0);
			Out.Way = bRaidAhead == (MyIndex == 0) ? 1 : -1;
			// (and never against the rules' own forecast over it: Midway as the Japanese read AHEAD SO FAR in green under
			// "Your chance now: about 0%", the screens' tester, 26 December 2026)
			if (MyChance >= 0.0 && (Out.Way > 0 ? MyChance < 0.4 : MyChance > 0.6)) Out.Way = 0;
			Out.Word = Out.Way > 0 ? "AHEAD" : Out.Way < 0 ? "BEHIND" : "";
			// (nothing more to come under THE FIGHT IS OVER: the film critic, 26 December 2026)
			if (!bDone) Out.Word += Out.Word.empty() ? "SO FAR" : " SO FAR";
		}
		if (Mine + Their > 0)
		{
			Out.Why = "Aircraft lost: yours " + std::to_string(Mine) + ", " + (Theirs.empty() ? std::string("theirs") : Theirs) + " " + std::to_string(Their);
		}
		auto Add = [&Out](const std::string& Words) { Out.Why += (Out.Why.empty() ? "" : "  \xC2\xB7  ") + Words; };
		if (bSky) return Out;
		if (ShipsHit > 0)
		{
			// (a ship lost to fire is ablaze and afloat in the picture to the battle's end: she is not told as sunk)
			const int Ablaze = std::clamp(ShipsAblaze, 0, std::max(ShipsSunk, 0)), Down = ShipsSunk - Ablaze;
			Add("Ships hit: " + std::to_string(ShipsHit) + (Down > 0 ? ", sunk: " + std::to_string(Down) : std::string()) + (Ablaze > 0 ? ", ablaze: " + std::to_string(Ablaze) : std::string()));
		}
		else if (Head.bCut) Add("The rail line is cut");
		else if (Head.bRuined) Add("A factory is wrecked");
		else if (Head.Worth >= 0.5)
		{
			const int Worth = static_cast<int>(std::lround(Head.Worth));
			Add((Board.bFields ? "Airfield damage worth " : "Bomb damage worth ") + std::to_string(Worth) + " aircraft");
		}
		else if (bToFall) Add("The bombs are still to fall");
		else if (bFalling) Add(bShips ? "The attack on the ships is going in" : "The bombs are falling");
		// (the last bomb down and nothing struck: what he came for, not the aircraft lost alone. The air tester, 26 December 2026)
		else if (bShips && (bGone || Head.bWinding || bDone)) Add("No ship hit");
		return Out;
	}

	std::string ChanceLine(double Card, double Now, bool bTight)
	{
		if (bTight)
		{
			return "Chance: " + ChanceOf(Now);
		}
		const std::string Is = ChanceOf(Now), Was = Card >= 0.0 ? ChanceOf(Card) : Is;
		return "Your chance now: " + Is + (Was == Is ? std::string() : " (" + (Was.rfind("about ", 0) == 0 ? Was.substr(6) : Was) + " before takeoff)");
	}

	std::string FastSays(const std::string& Tag)
	{
		const std::string Fast = "\xC3\x97" "10 ";
		if (Tag.rfind(Fast, 0) != 0) return Tag;
		std::string Rest = Tag.substr(Fast.size());
		for (char& C : Rest) C = static_cast<char>(std::tolower(static_cast<unsigned char>(C)));
		if (Rest == "until the formations meet") Rest = "until the fighters meet";
		return "Running fast " + Rest;
	}

	std::string Verdict(const std::string& Level, double Ratio)
	{
		if (Level.empty()) return Level;
		const std::string Close = "CLOSE ";
		if (Level.rfind(Close, 0) == 0)
		{
			// ("Close" reads as "shut this"; and the rules' middle band reaches to two to one, too far for a narrow win)
			return ((Ratio >= 1.5 || Ratio <= 1.0 / 1.5) ? "A " : "A NARROW ") + Level.substr(Close.size());
		}
		return (std::string("AEIOU").find(Level[0]) != std::string::npos ? "AN " : "A ") + Level;
	}

	std::string LineOf(const Told& T, const std::string& Name)
	{
		if (T.Count <= 1) return T.Text;
		if (T.What == "air:ship-sunk")
		{
			// ("The battleship Idaho, the carrier Wasp and 3 more enemy ships are sinking or wrecked.": the great ships by
			// name, three at the most, and the rest counted)
			const int Named = std::min(3, static_cast<int>(T.Ships.size())), Rest = T.Count - Named;
			std::string Who;
			for (int K = 0; K < Named; ++K) Who += (K == 0 ? "The " : K == Named - 1 && Rest == 0 ? " and the " : ", the ") + T.Ships[static_cast<size_t>(K)];
			if (Rest > 0) Who += (Named > 0 ? " and " : "") + (Rest == 1 ? std::string("one") : std::to_string(Rest)) + (Named > 0 ? " more" : "") + (T.bMine ? " enemy ship" : " of your ship") + (T.bMine && Rest == 1 ? "" : "s");
			return Who + " are sinking or wrecked.";
		}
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
		return What == "air:straggle" || What == "air:fireout" || What == "air:limped" || What.rfind("air:hold", 0) == 0 || What == "withdrawn";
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
		const std::string Counts = ForTheSky(Kind) && !Board.bFields ? "It moves with the aircraft each side has lost."
			: ForTheSky(Kind) ? "It moves with the aircraft each side has lost, and with what the bombs do to the airfields."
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

	std::string MapPlace(const std::string& Place)
	{
		for (const char* Lead : { "the waters ", "The waters ", "the ", "The " })
		{
			const size_t Long = std::string(Lead).size();
			if (Place.size() > Long && Place.compare(0, Long, Lead) == 0) return Place.substr(Long);
		}
		return Place;
	}

	std::string RowName(const std::string& Name)
	{
		const std::string Wing = " strike wing";
		const bool bWing = Name.size() > Wing.size() && Name.compare(Name.size() - Wing.size(), Wing.size(), Wing) == 0;
		return bWing ? Name.substr(0, Name.size() - Wing.size()) + " bombers" : Name;
	}

	std::vector<ShortName> ShorterNames(const std::string& Name)
	{
		std::vector<ShortName> Out;
		auto Offer = [&Out](const std::string& Text, bool bCode)
		{
			if (!Text.empty() && (Out.empty() || Out.back().Text != Text)) Out.push_back({ Text, bCode });
		};
		static const char* const Shorter[][2] = { { "AND", "&" }, { "SQUADRON", "Sqn." }, { "FIGHTER", "Ftr." }, { "FIGHTERS", "Ftrs." }, { "BOMBERS", "Bmrs." }, { "GROUP", "Gp." }, { "AVIATION", "" },
			{ "BOMBER", "Bmr." }, { "DIVISION", "Div." }, { "REGIMENT", "Regt." } };
		std::string Now = Name;
		for (const auto& Pair : Shorter)
		{
			Now = Turned(Now, Pair[0], Pair[1]);
			if (Now != Name) Offer(Now, false);
		}
		// A carrier wing by its fleet alone: "HOME FLEET" twice, the card's sign saying which are the fighters, where "HOME
		// FLEET C..." stood beside "HOME FLEET S...".
		const size_t Wing = std::min(Name.find(" carrier "), Name.find(" strike wing"));
		if (Wing != std::string::npos && Wing > 0)
		{
			Offer(Name.substr(0, Wing), true);
			return Out;
		}
		// Part of a strike on ships (src/battle/air/ships.ts PART_NAME): what it flies says more than whose it is, so of "HOME
		// FLEET TORPEDO PLANES" the fleet goes first; the enemy's are never on a card.
		for (const char* Kind : { "torpedo planes", "dive bombers", "level bombers" })
		{
			const size_t From = Name.rfind(Kind);
			if (From != std::string::npos && From > 0 && From + std::string(Kind).size() == Name.size())
			{
				Offer(Name.substr(From), true);
				return Out;
			}
		}
		if (!HasDigit(Name))
		{
			return Out;
		}
		// Part of a bigger formation (src/battle/air/squadrons.ts partName): "X (4 of 10)", "II. Gruppe, X", "X, 2nd Wing".
		const size_t Of = Name.rfind(" ("), Comma = Name.find(", ");
		if (Of != std::string::npos && std::atoi(Name.c_str() + Of + 2) > 0)
		{
			const int K = std::atoi(Name.c_str() + Of + 2);
			const std::string Whole = CodeOf(Name.substr(0, Of));
			Offer(Whole + Name.substr(Of), true);
			Offer(HasDigit(Whole.substr(0, 1)) ? std::to_string(K) + "/" + Whole : Placed(K) + " " + Whole, true);
			if (HasDigit(Whole.substr(0, 1))) Offer(std::to_string(K) + "/" + Unplaced(Whole), true);
			Offer(Placed(K), true);
		}
		else if (Comma != std::string::npos && Numbers(WordsOf(Name).front()) && !HasDigit(Name.substr(0, Comma)))
		{
			const std::string First = WordsOf(Name).front(), Whole = CodeOf(Name.substr(Comma + 2));
			Offer(Name.substr(0, Comma + 2) + Whole, true);
			Offer(First + "/" + Whole, true);
			std::string Close = First.substr(0, First.find('.')) + "/" + Whole;
			Close.erase(std::remove(Close.begin(), Close.end(), ' '), Close.end());
			Offer(Close, true);
		}
		else if (Comma != std::string::npos && std::atoi(Name.c_str() + Comma + 2) > 0)
		{
			const std::string Part = Name.substr(Comma + 2), Whole = CodeOf(Name.substr(0, Comma));
			Offer(Whole + ", " + Part, true);
			Offer(HasDigit(Whole.substr(0, 1)) ? std::to_string(std::atoi(Part.c_str())) + "/" + Whole : WordsOf(Part).front() + " " + Whole, true);
			// ("1/8 GBFD" where "1/8TH GBFD" has no room: the wing's number alone stood on the cards of three divisions at once,
			// four cards "1ST" side by side over Berlin with 61 squadrons, the air tester's find of 26 December 2026)
			if (HasDigit(Whole.substr(0, 1))) Offer(std::to_string(std::atoi(Part.c_str())) + "/" + Unplaced(Whole), true);
			Offer(WordsOf(Part).front(), true);
		}
		else
		{
			const std::string Whole = CodeOf(Name);
			Offer(Whole, true);
			Offer(Unplaced(Whole), true);
			std::string Bare;
			for (const std::string& Word : WordsOf(Whole))
			{
				if (Numbers(Word)) Bare += (Bare.empty() ? "" : " ") + Word;
			}
			Offer(Bare, true);
		}
		return Out;
	}

	std::string HintOf(const std::string& Action, bool bNight, bool bBombs)
	{
		// (a night raid's bombers: what the height does to their bombs, as src/battle/air/night.ts has it)
		if (bNight && Action == "high") return "Fly high. Guns hit you about half as often and fewer searchlights find you, but your bombs fall wider.";
		if (bNight && Action == "low") return "Fly low. Your bombs fall closer together, but guns hit you 50% more often and more searchlights find you.";
		// (by day the same choice, as src/battle/air/day.ts has it)
		if (bBombs && Action == "high") return "Fly high. Guns hit you about half as often and you are harder to dive on, but your bombs fall wider. The climb is slow.";
		if (bBombs && Action == "low") return "Fly low. Your bombs fall closer together, but guns hit you 50% more often and fighters above can dive on you.";
		struct Hint
		{
			const char* Action;
			const char* Says;
		};
		static const Hint Hints[] = {
			{ "hold", "The fighters circle where they are until you send them on." },
			{ "breakoff", "The squadron leaves the fight and flies home for good. Bombers that have not bombed yet let their bombs go." },
			{ "low", "Fly low. Guns on the ground hit you 50% more often, and fighters above can dive on you." },
			{ "middle", "Fly at the middle height." },
			{ "high", "Fly high. Guns on the ground hit you about half as often, and fighters can dive on what is below. The climb is slow." },
			{ "jettison", "The bombers drop their bombs where they are and turn for home. The target is not hit." },
			{ "close", "Your fighters stay beside the bombers and fight only what comes at them." },
			{ "ahead", "Your fighters fly ahead of the bombers and clear the way. The bombers are more alone while they do." },
			{ "fighters", "Take all your fighter squadrons in hand at once. Press it again for only those not in a fight." },
			{ "moment", "Go to what matters most now and stay with it. No order is given. Esc goes back to the whole fight." },
			{ "hunt", "Your fighters leave the bombers and go after the enemy's fighters." },
			{ "strafe", "Your fighters go down to the road and shoot up the column. Its guns shoot back." },
			{ "flares:red", "Bomb on the red target flares as they lie. One run and home, but the first flares often fall wide." },
			{ "flares:green", "Fly one more circle over the target and bomb on the green flares, which mostly fall closer. The guns and night fighters get longer at you." },
			{ "corkscrew", "The bombers weave steeply to shake off a searchlight or a night fighter. They cannot bomb while they do." },
			{ "breakoffall", "Every squadron turns for home and the battle ends, most often as a defeat. You are asked first." },
			{ "staff", "Your staff fights the rest of this battle for you, and you see the result. You are asked first." },
			{ "ride", "Watch from right behind one aircraft, as in a film. Esc or C comes back." },
			{ "lock", "Fly with the squadron's leader. Drag to look all the way round it, scroll to come closer. A click on any aircraft or ship does the same." },
			{ "map", "Show or hide the small map of the sky." },
			{ "cards", "Show the next of your squadrons' cards. There are more than fit here at once." },
			{ "speed:0", "Stop the clock. You can look round and give orders while it stands." },
			{ "speed:0.5", "Half pace, for the thick of the fight." },
			{ "speed:1", "The battle's own pace." },
			{ "speed:2", "Twice as fast." },
			{ "speed:4", "Four times as fast, for the long flight." },
			{ "pace:slower", "One step slower. The minus key does the same." },
			{ "pace:faster", "One step faster. The plus key does the same." } };
		for (const Hint& One : Hints)
		{
			if (Action == One.Action) return One.Says;
		}
		return std::string();
	}

	std::string OrderSays(const std::string& Action, bool bDefends)
	{
		if (Action == "close") return "They stay beside the bombers and turn on whatever comes at them. It is the bombers' best cover.";
		if (Action == "ahead") return "They clear the way ahead. The bombers have less cover while they do.";
		if (Action == "hunt")
		{
			return bDefends ? "They go after the enemy's fighters first, not the bombers."
				: "They leave the bombers and go after the enemy's fighters. Expect to lose more bombers.";
		}
		if (Action == "hold") return bDefends ? "They circle here until you send them on." : "They circle here until you send them on. The bombers fly on without them.";
		if (Action == "low") return "They go down low. Enemy fighters above can dive on them, and guns on the ground hit more often.";
		return std::string();
	}
}
