#pragma once

// What a burst on a ship does to her guns (rows seagunsout and flyShipGunsOut; the owner, 26 December 2026: "if a gun is hit it is
// then out of commission and cant keep shooting"). Her light guns stand in the open with their crews about them, behind thin
// shields at the most: a shell or a bomb that bursts within a few metres of one ends it. A main turret stands behind armour: it
// takes a big shell's or a bomb's burst on its own roof. Plain C++, no engine: Battle/AirStageGunsOut.cpp asks, Tools/ship_guns
// holds it to its word.

#include <string>

namespace ShipGunReach
{
	/** How far from the middle of a burst of that size row of the effects kit's a light gun is out, metres; 0: none is. */
	inline double Of(const std::string& Row)
	{
		return Row == "bomb500" ? 9.0 : Row == "bomb250" ? 7.0 : Row == "how150" ? 5.0 : Row == "how105" || Row == "gun75" ? 3.2 : 0.0;
	}

	/** The same of a gun along her side (ShipSideGuns), from its trunnions, where a light gun is out within Reach: it stands behind
	 * a shield or plates, but is some metres wide itself. */
	inline double OfSide(double Reach) { return Reach > 0.0 ? 1.0 + 0.6 * Reach : 0.0; }

	/** Whether a burst of that row on a main turret's own roof puts it out. */
	inline bool Turrets(const std::string& Row)
	{
		return Row == "bomb500" || Row == "bomb250" || Row == "how150" || Row == "how105";
	}

	/** The size row the shell bursts with that puts a turret out: as the looks' own (fates.json's sizes at sea). Struck by nothing
	 * seen (empty), what stands ready in it goes up: a shell's. A burst that has been drawn ("burst") is not drawn again. */
	inline const char* RowOf(const std::string& Strike)
	{
		return Strike == "burst" ? "" : Strike == "shell_heavy" ? "bomb500" : Strike == "shell_light" ? "how105" : "how150";
	}

	/** 0 to 1, always the same for that gun of that ship and that question of it. */
	inline double Chance(int Ship, int Gun, int Ask)
	{
		unsigned long long X = static_cast<unsigned long long>(Ship) * 1000003ull + static_cast<unsigned long long>(Gun) * 8191ull + static_cast<unsigned long long>(Ask) * 131ull + 0x9E3779B97F4A7C15ull;
		X = (X ^ (X >> 30)) * 0xBF58476D1CE4E5B9ull;
		X = (X ^ (X >> 27)) * 0x94D049BB133111EBull;
		return static_cast<double>((X ^ (X >> 31)) >> 11) / 9007199254740992.0;
	}

	/** How long a turret that is out burns and smokes, seconds: her men have it out in one to four minutes. */
	inline double Smokes(int Ship, int Gun) { return 70.0 + 170.0 * Chance(Ship, Gun, 7); }
}
