#pragma once

#include <string>

/**
 * Whose ships a navy sails, by one rule for every reader (the stage's models, her guns, the show's calibres). Plain C++,
 * with no engine in it, so that the cloud tests read it too.
 */
namespace NavyKin
{
	/**
	 * The navy whose ships Nation's are, as the models' files and the guns' tables name it: the dominions' and India's
	 * are Britain's, Vichy's and Free France's are France's (the kin of the rules' data, data/campaign/arsenal.json
	 * plans.kin, which the cloud test holds this to), and Japan and Britain by either way of writing them. Any other is
	 * her own: a navy with no ships of its own gets the plain ones where its files are looked for.
	 */
	inline std::string ShipsOf(const std::string& Nation)
	{
		if (Nation == "JPN") return "JAP";
		if (Nation == "GBR") return "UK";
		for (const char* Dominion : { "CAN", "AUS", "NZL", "SAF", "IND" })
		{
			if (Nation == Dominion) return "UK";
		}
		if (Nation == "VIC" || Nation == "FFR") return "FRA";
		return Nation;
	}
}
