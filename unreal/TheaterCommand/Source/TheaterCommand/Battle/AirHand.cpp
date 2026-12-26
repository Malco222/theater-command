#include "Battle/AirHand.h"

#include <algorithm>

namespace AirHand
{
	namespace
	{
		bool TakesOrders(const AirShow::Group& G)
		{
			return G.bFighter && G.Figures > 0 && G.Doing != AirShow::Act::Down && G.Doing != AirShow::Act::Rout && G.Job != "wait" && G.Job != "home" && G.Job != "strafe"
				&& G.State != "gone" && G.State != "withdrawn" && G.State != "routing";
		}

		bool Fights(const AirShow::Group& G) { return G.Doing == AirShow::Act::Fight || G.Engaged >= 0; }

		bool Same(std::vector<int> A, std::vector<int> B)
		{
			std::sort(A.begin(), A.end());
			std::sort(B.begin(), B.end());
			return A == B;
		}
	}

	std::vector<int> Fighters(const std::map<int, AirShow::Group>& Groups, int Side, bool bFree)
	{
		std::vector<int> Out;
		for (const auto& [Id, G] : Groups)
		{
			if (G.Side == Side && TakesOrders(G) && !(bFree && Fights(G))) Out.push_back(Id);
		}
		return Out;
	}

	std::vector<int> Next(const std::map<int, AirShow::Group>& Groups, int Side, const std::vector<int>& Hand)
	{
		const std::vector<int> All = Fighters(Groups, Side, false);
		if (!Same(All, Hand)) return All;
		const std::vector<int> Free = Fighters(Groups, Side, true);
		return Free.empty() ? All : Free;
	}

	std::string Says(const std::map<int, AirShow::Group>& Groups, int Side, const std::vector<int>& Took)
	{
		const size_t All = Fighters(Groups, Side, false).size(), Free = Fighters(Groups, Side, true).size();
		if (All == 0) return "None of your fighter squadrons can take an order now.";
		if (Took.size() == All && Free > 0 && Free < All)
		{
			return "All your fighters. Press 0 again for the " + std::to_string(Free) + " not in a fight.";
		}
		if (Took.size() == Free && Free < All) return Free == 1 ? "The one squadron not in a fight." : "The squadrons not in a fight.";
		return std::string();
	}

	bool Spent(const AirShow::Group& G) { return G.bFighter && G.Job == "home" && G.Ammo <= 0.0; }

	std::string SpentSays(const std::map<int, AirShow::Group>& Groups, int Side, const std::vector<int>& Hand, bool bZero)
	{
		if (Hand.empty()) return std::string();
		for (const int Id : Hand)
		{
			const auto At = Groups.find(Id);
			if (At == Groups.end() || !Spent(At->second)) return std::string();
		}
		const std::string Why = Hand.size() == 1 ? "Out of ammunition: it flies home to rearm." : "Out of ammunition: they fly home to rearm.";
		return bZero && !Fighters(Groups, Side, false).empty() ? Why + " Press 0 for those who can still fight." : Why;
	}
}
