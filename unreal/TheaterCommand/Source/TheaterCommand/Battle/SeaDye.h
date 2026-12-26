#pragma once

// The colour a ship's shells give the water they throw up (release 2, row "seadye"). The big guns' shells of some navies
// carried a little dye under their pointed caps, another for each ship, so that a gunner with three of his own ships firing
// at one enemy could tell which of the columns beside her were his. The American, British, French and Japanese navies did
// (their cruisers' 8-inch shells too: the San Francisco's were green); the German, Italian and Soviet ones did not, and the
// Japanese 46 cm shell had none (the historian, 22 November: Effects/battle-fx.json, sea_splash.dyes; the French, yellow and
// orange first: navweaps.com). So here: battleships and heavy cruisers of those four navies, each with a colour no other ship
// of the battle has, in the order in which they open fire; a ship that finds all six taken fires white water, like every
// smaller gun. By the navy, never by the year. Engine-free: the show (SeaShow) asks it, the scene hands the answer to the
// effects kit, and Tools/sea_show/sea_guns_test.cpp holds it in the cloud.

#include <map>
#include <set>
#include <string>
#include <vector>

namespace SeaDye
{
	/** A navy's dyes (NavyKin::ShipsOf's name for it), the one its ships load first in front. */
	inline const std::vector<std::string>& Of(const std::string& Navy)
	{
		static const std::map<std::string, std::vector<std::string>> Each = {
			{ "USA", { "orange", "green", "blue", "red", "yellow", "pink" } },
			{ "UK", { "red", "yellow", "green", "orange", "blue", "pink" } },
			{ "FRA", { "yellow", "orange", "red", "green", "blue", "pink" } },
			{ "JAP", { "red", "yellow", "pink", "green", "blue", "orange" } },
		};
		static const std::vector<std::string> None;
		const auto It = Each.find(Navy);
		return It == Each.end() ? None : It->second;
	}

	/** What each ship of one battle has loaded, from the first salvo she fires on. */
	class Loads
	{
	public:
		/** Her dye; empty: none. Mm: her main guns' bore. */
		const std::string& For(int Ship, const std::string& Class, const std::string& Navy, double Mm)
		{
			const auto It = Hers.find(Ship);
			if (It != Hers.end())
			{
				return It->second;
			}
			std::string Dye;
			if ((Class == "bb" || Class == "ca") && Mm >= 200.0 && Mm < 450.0)
			{
				for (const std::string& One : Of(Navy))
				{
					if (Taken.insert(One).second)
					{
						Dye = One;
						break;
					}
				}
			}
			return Hers.emplace(Ship, Dye).first->second;
		}
		/** What she has loaded; empty: none, or she has not fired yet. */
		std::string Has(int Ship) const
		{
			const auto It = Hers.find(Ship);
			return It == Hers.end() ? std::string() : It->second;
		}

	private:
		std::map<int, std::string> Hers;
		std::set<std::string> Taken;
	};
}
