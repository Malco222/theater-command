// One card for a whole air formation in a big raid (AirWings.h).

#include "Battle/AirWings.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace AirWings
{
	namespace
	{
		/** A Roman number and its full stop ("II."), as a Geschwader's Gruppen are counted. */
		bool Roman(const std::string& Word)
		{
			return Word.size() > 1 && Word.back() == '.' && Word.find_first_not_of("IVX") == Word.size() - 1;
		}

		bool Ends(const std::string& Name, const std::string& With)
		{
			return Name.size() > With.size() && Name.compare(Name.size() - With.size(), With.size(), With) == 0;
		}
	}

	std::string FormationOf(const std::string& Name)
	{
		// "1st Sentai (2 of 3)"
		const size_t Open = Name.rfind(" (");
		if (Open != std::string::npos && Name.back() == ')' && std::atoi(Name.c_str() + Open + 2) > 0 && Name.find(" of ", Open) != std::string::npos)
		{
			return Name.substr(0, Open);
		}
		// "II. Gruppe, 1. Jagddivision"; "5th Guards Fighter Aviation Division, 2nd Regiment"
		const size_t Comma = Name.rfind(", ");
		if (Comma != std::string::npos)
		{
			const size_t Space = Name.find(' ');
			if (Space < Comma && Roman(Name.substr(0, Space)) && Name.substr(Space + 1, Comma - Space - 1) == "Gruppe")
			{
				return Name.substr(Comma + 2);
			}
			if (std::atoi(Name.c_str() + Comma + 2) > 0)
			{
				return Name.substr(0, Comma);
			}
		}
		// "II./JG 1"
		const size_t Slash = Name.find('/');
		if (Slash != std::string::npos && Roman(Name.substr(0, Slash)))
		{
			return Name.substr(Slash + 1);
		}
		// "56th Fighter Group A" and "B"
		for (const char* const Of : { " Group A", " Group B", " FG A", " FG B", " PG A", " PG B" })
		{
			if (Ends(Name, Of))
			{
				return Name.substr(0, Name.size() - 2);
			}
		}
		return std::string();
	}

	std::vector<Wing> Cards(const std::vector<Squadron>& His, bool bShare)
	{
		std::vector<Wing> Out;
		const bool bMany = bShare && static_cast<int>(His.size()) > Keys;
		std::vector<std::string> Parents;
		for (size_t K = 0; K < His.size(); ++K)
		{
			const Squadron& One = His[K];
			const std::string Parent = bMany && One.bFighter ? FormationOf(One.Name) : std::string();
			const auto Had = Parent.empty() ? Parents.end() : std::find(Parents.begin(), Parents.end(), Parent);
			if (Had != Parents.end())
			{
				Wing& Card = Out[static_cast<size_t>(Had - Parents.begin())];
				Card.Name = Parent;
				Card.Of.push_back(static_cast<int>(K));
				continue;
			}
			Out.push_back({ One.Name, One.bFighter, { static_cast<int>(K) } });
			Parents.push_back(Parent);
		}
		OneFleet(Out);
		return Out;
	}

	void OneFleet(std::vector<Wing>& Of)
	{
		// (the names as data/campaign/carriers.json and PART_NAME of src/battle/air/ships.ts make them)
		static const char* const Flies[][2] = { { " carrier fighters", "Carrier fighters" }, { " strike wing", "Carrier bombers" }, { " torpedo planes", "Torpedo planes" },
			{ " dive bombers", "Dive bombers" }, { " level bombers", "Level bombers" } };
		std::string Fleet;
		std::vector<std::pair<size_t, const char*>> Found;
		for (size_t K = 0; K < Of.size(); ++K)
		{
			for (const auto& Each : Flies)
			{
				if (!Ends(Of[K].Name, Each[0])) continue;
				const std::string Whose = Of[K].Name.substr(0, Of[K].Name.size() - std::string(Each[0]).size());
				if (!Fleet.empty() && Whose != Fleet) return;
				Fleet = Whose;
				Found.push_back({ K, Each[1] });
				break;
			}
		}
		if (Found.size() < 2) return; // (one alone keeps its whole name)
		for (const auto& [K, Name] : Found) Of[K].Name = Name;
	}

	std::vector<int> Flying(const std::vector<Squadron>& His, const Wing& Card)
	{
		std::vector<int> Out;
		for (const int K : Card.Of)
		{
			if (!His[static_cast<size_t>(K)].bGone) Out.push_back(His[static_cast<size_t>(K)].Id);
		}
		return Out;
	}

	int Aircraft(const std::vector<Squadron>& His, const Wing& Card)
	{
		int Out = 0;
		for (const int K : Card.Of) Out += His[static_cast<size_t>(K)].bGone ? 0 : His[static_cast<size_t>(K)].Aircraft;
		return Out;
	}

	Doing DoingOf(const std::vector<Squadron>& His, const Wing& Card)
	{
		struct Count
		{
			std::string Word;
			int N = 0;
			bool bWarn = false;
		};
		std::vector<Count> Words;
		Doing Out;
		for (const int K : Card.Of)
		{
			const Squadron& One = His[static_cast<size_t>(K)];
			if (One.bGone) continue;
			++Out.All;
			// (beside, above and ahead of the bombers are one job to a whole formation)
			const std::string Word = Card.Whole() && One.Doing.size() > 12 && One.Doing.rfind("THE BOMBERS") == One.Doing.size() - 11 ? "ESCORTING" : One.Doing;
			const auto Had = std::find_if(Words.begin(), Words.end(), [&One, &Word](const Count& Each) { return Each.Word == Word && Each.bWarn == One.bWarn; });
			if (Had == Words.end()) Words.push_back({ Word, 1, One.bWarn });
			else ++Had->N;
		}
		if (Out.All == 0)
		{
			// (none of them flies: the last word of the first, "GONE" or "LANDED")
			Out.Word = Card.Of.empty() ? std::string() : His[static_cast<size_t>(Card.Of.front())].Doing;
			return Out;
		}
		const Count* Most = nullptr;
		for (const Count& Each : Words)
		{
			const bool bCalls = Each.bWarn && Each.N * 3 >= Out.All, bHad = Most && Most->bWarn;
			if (!Most || (bCalls && !bHad) || (bCalls == bHad && Each.N > Most->N && (!Each.bWarn || bCalls))) Most = &Each;
		}
		Out.Word = Most->Word;
		Out.Say = Most->N;
		Out.bWarn = Most->bWarn;
		return Out;
	}
}
