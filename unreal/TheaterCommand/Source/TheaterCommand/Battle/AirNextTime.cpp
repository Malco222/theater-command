#include "Battle/AirNextTime.h"

#include "Battle/AirHudWords.h"

#include <cstdio>
#include <cstdlib>

namespace AirNextTime
{
	namespace
	{
		/** What follows "Key": in an order (AirDesk writes them without spaces). */
		std::string After(const std::string& Command, const char* Key)
		{
			const std::string Whole = std::string("\"") + Key + "\":";
			const size_t At = Command.find(Whole);
			return At == std::string::npos ? std::string() : Command.substr(At + Whole.size());
		}

		std::vector<int> UnitsOf(const std::string& Command)
		{
			std::vector<int> Out;
			const std::string List = After(Command, "units");
			if (List.empty() || List[0] != '[')
			{
				return Out;
			}
			const char* At = List.c_str() + 1;
			while (*At && *At != ']')
			{
				char* End = nullptr;
				const long Id = std::strtol(At, &End, 10);
				if (End == At)
				{
					break;
				}
				Out.push_back(static_cast<int>(Id));
				At = *End == ',' ? End + 1 : End;
			}
			return Out;
		}

		/** "2 of your 5 fighter squadrons", "all 3 of your fighter squadrons", "your fighter squadron". */
		std::string Share(int Some, int All)
		{
			if (All == 1)
			{
				return "your fighter squadron";
			}
			return (Some >= All ? "all " + std::to_string(All) + " of your" : std::to_string(Some) + " of your " + std::to_string(All)) + " fighter squadrons";
		}

		std::string Times(int N) { return N == 1 ? "once" : N == 2 ? "twice" : std::to_string(N) + " times"; }

		/** A day with a lesson in it: a loss, a win that cost too much, and a win the card itself calls narrow. */
		bool WentBadly(const std::string& Level, double Ratio)
		{
			return Level.find("DEFEAT") != std::string::npos || Level.rfind("PYRRHIC", 0) == 0
				|| (Level.rfind("CLOSE", 0) == 0 && AirHudWords::Verdict(Level, Ratio).rfind("A NARROW ", 0) == 0);
		}
	}

	void Ledger::Took(const std::string& Command, bool bMet)
	{
		const std::string Do = After(Command, "do");
		auto Is = [&Do](const char* Word) { return Do.rfind(std::string("\"") + Word + "\"", 0) == 0; };
		if (Is("dice") || Is("withdrawAll"))
		{
			bLeft = true;
			return;
		}
		const std::vector<int> Units = UnitsOf(Command);
		if (Is("air:flares"))
		{
			bWaited = bWaited || (!Units.empty() && After(Command, "wait").rfind("true", 0) == 0);
			return;
		}
		if (Is("air:band"))
		{
			const int To = std::atoi(After(Command, "band").c_str());
			bEarlyHigh = bEarlyHigh || (To == 2 && !bMet);
			for (const int Id : Units)
			{
				Band[Id] = To;
				if (To == 2 && bMet)
				{
					Climbed.insert(Id);
				}
			}
			return;
		}
		const bool bAt = Is("attack") || Is("air:hunt"), bAway = bAt || Is("move") || Is("hold"), bBack = Is("air:escort");
		for (const int Id : Units)
		{
			if (bAt)
			{
				Sent.insert(Id);
			}
			if (bAway)
			{
				Gone.insert(Id);
			}
			else if (bBack)
			{
				Gone.erase(Id);
			}
		}
	}

	void Ledger::Told(const std::string& What, int Side, int Unit)
	{
		if (What == "air:bounce" && (Side == 0 || Side == 1))
		{
			++Dived[Side];
			Who[Side].insert(Unit);
		}
	}

	int Ledger::Low(const std::vector<int>& Of) const
	{
		int N = 0;
		for (const int Id : Of)
		{
			const auto At = Band.find(Id);
			N += At != Band.end() && At->second == 0 ? 1 : 0;
		}
		return N;
	}

	int Ledger::Count(const std::set<int>& In, const std::vector<int>& Of)
	{
		int N = 0;
		for (const int Id : Of)
		{
			N += In.count(Id) ? 1 : 0;
		}
		return N;
	}

	Day DayOf(const AirDesk::Card& Card, const std::vector<AirDesk::Tag>& Tags, int Side, bool bOffer, bool bNight, bool bMet, const AirFeed::NightNow& Night, double Ratio)
	{
		Day Out;
		Out.Level = Card.Level;
		Out.Ratio = Ratio;
		Out.Side = Side;
		Out.bOffer = bOffer;
		Out.bNight = bNight;
		Out.bMet = bMet;
		Out.bLittle = !Card.Stamp.empty();
		const AirFeed::NightNow::Flares* const Red = bNight ? Night.Of(false) : nullptr;
		Out.RedWide = Red && Red->How == "poor" ? Red->Off : 0.0;
		for (const AirDesk::Tag& T : Tags)
		{
			if (T.bMine && T.bFighter)
			{
				Out.Fighters.push_back(T.Id);
			}
		}
		Out.FightersFlew = Card.Fighters[0].Flew;
		Out.Bombers = Card.Bombers[0].Flew;
		Out.BombersLost = Card.Bombers[0].Lost;
		Out.TheirBombers = Card.Bombers[1].Flew;
		Out.TheirFighters = Card.Fighters[1].Flew;
		return Out;
	}

	std::string Tip(const Day& Of, const Ledger& Book)
	{
		if (!WentBadly(Of.Level, Of.bLittle ? 1.0 : Of.Ratio)) // (stamped LITTLE GAINED, the card calls no win clear)
		{
			return std::string();
		}
		if (Of.Side == 0 && Of.bNight && Of.RedWide > 0.0 && !Book.Waited() && !Book.Left())
		{
			char Off[16];
			std::snprintf(Off, sizeof(Off), "%.1f km", Of.RedWide / 1000.0);
			return std::string("The red flares fell ") + Off + " wide, and your bombers aimed at them. On such a night WAIT FOR THE GREEN: the bombs do about twice as much, though more bombers are lost.";
		}
		if (Of.Side == 0 && Of.bLittle)
		{
			return "Your raid got through, but there was little there to hit. A target with more factories gives the same bombs more to do.";
		}
		if (Of.Side == 0 && (Of.bNight || !Of.bMet))
		{
			return std::string(); // (no fighter goes along by night, and with nobody met none of them could have done better)
		}
		const int All = static_cast<int>(Of.Fighters.size());
		if (Of.Side == 0 && Of.Bombers > 0 && All == 0 && Of.FightersFlew == 0)
		{
			// (the target first: in 377 of 392 such raids out of saved wars no fighter could have gone, the air tester's find 61
			// of 26 December 2026, and "SEND FIGHTERS TOO adds all that can reach the target" sent him to a button not there)
			return std::string("Your bombers flew without fighters, and such raids are seldom won. Pick a target your fighters can reach too: ")
				+ (Of.bOffer ? "its card then offers SEND FIGHTERS TOO." : "its card then lists them under COULD JOIN.");
		}
		if (All == 0 || Book.Left())
		{
			return std::string(); // (what the staff did with them, or a day he gave up himself, is no lesson of his orders)
		}
		// (a lesson is drawn from at least half his fighters, never from one squadron of many)
		auto Most = [All](int N) { return 2 * N >= All && N > 0; };
		if (Of.Side == 0)
		{
			if (Of.FightersFlew > 0 && Of.TheirFighters >= 3 * Of.FightersFlew)
			{
				return std::to_string(Of.TheirFighters) + " enemy fighters met your " + std::to_string(Of.FightersFlew)
					+ ". Look for a target with fewer of theirs, or one that more of your own can reach.";
			}
			if (const int Low = Book.Low(Of.Fighters); Most(Low))
			{
				return "You took " + Share(Low, All) + " low, where the enemy can dive on them. Keep them as high as the bombers, or higher.";
			}
			if (const int Away = Book.Away(Of.Fighters); Most(Away) && Of.Bombers > 0 && Of.BombersLost > 0)
			{
				return "You sent " + Share(Away, All) + " away from the bombers. Fighters left beside them save about one lost bomber in four.";
			}
		}
		if (const int Late = Book.LateHigh(Of.Fighters); Most(Late))
		{
			return "You sent " + Share(Late, All) + " high with the fight already on. A climbing squadron hits a third less hard: send them up before the two sides meet.";
		}
		if (Book.Asked() && !Book.EarlyHigh())
		{
			const int Mine = Book.Dives(Of.Side), Theirs = Book.Dives(1 - Of.Side);
			if (Of.Side == 1 && Theirs > Mine) // (a raider's fighters dive on fighters alone; a defender's on bombers too)
			{
				return "Their fighters dived on yours " + Times(Theirs) + " from above, and yours " + (Mine == 0 ? std::string("never on them") : "on them only " + Times(Mine))
					+ ". Press U in the opening film, and yours climb above them first.";
			}
			if (const int Divers = Book.Divers(Of.Side); Divers < All)
			{
				return (Divers == 0 ? "None" : "Only " + std::to_string(Divers)) + std::string(" of your ") + (All == 1 ? "fighters" : std::to_string(All) + " fighter squadrons")
					+ " struck from above, where a dive hits 50% harder. Press U in the opening film, and they climb first.";
			}
		}
		if (Of.Side == 1 && Of.TheirBombers > 0 && Book.SentAt(Of.Fighters) == 0)
		{
			return "Your fighters had no order from you. Sent at the enemy's fighters (HUNT, key F), they stop more raids.";
		}
		return std::string();
	}
}
