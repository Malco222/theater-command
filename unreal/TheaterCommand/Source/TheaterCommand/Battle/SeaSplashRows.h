#pragma once

// Which row of the effects recipe a column of water at sea is drawn by, with the sea's two splash switches on or off
// (release 2; both off by default until their Mac pictures pass):
//  - -TheaterSeaSplashes=1: the fleet action's shells, bombs, near misses, hits and exploding magazines throw the naval
//    rows of battle-fx-sea-splashes.json, by the shell's calibre;
//  - -TheaterSeaTorpedoColumn=1: a torpedo's column against a ship's side is sea_torpedo of battle-fx-sea-torpedo.json,
//    in the fleet action, and in the air scene at Pearl Harbor and Midway.
// Each is its own: either may be on alone. Off, every name here is the one the scene passed before these rows were made,
// and neither file is laid over the recipe, so the scene draws as it did, to the byte. Engine-free: the scene
// (SeaBattle.cpp, AirBattle.cpp) calls it, and Tools/sea_waves/measure_test.cpp holds it in the cloud.

#include <string>
#include <utility>
#include <vector>

namespace SeaSplashRows
{
	/** The two recipe files (Content/Effects), laid over battle-fx.json for the battle whose switch is on. */
	inline constexpr const char* SplashesFile = "battle-fx-sea-splashes.json";
	inline constexpr const char* TorpedoFile = "battle-fx-sea-torpedo.json";

	/** A shell's column where it falls in the sea. What: its weight as the show names it ("heavy", "medium", "light", and
	 * "small", a boat's or a merchant's deck gun, SeaShow::LandShells); CalibreMm: its bore where the show gives it, else 0.
	 * Off: the four land rows the scene has always passed. On: "small" is sea_small whatever its bore (a smaller column than
	 * a warship's shell of a bore near it); a warship's 60 to 114 mm sea_small, 115 to 169 (the 4.7 to 6 inch) sea_light,
	 * 170 to 249 (the 8 inch) sea_medium, 250 to 329 (the 11 and 12 inch) sea_heavy11, 330 to 419 (the 14 to 16 inch)
	 * sea_heavy, 420 and up (the 18 inch) sea_heavy18; a light anti-aircraft gun's round, under 60, the kit's light shell's
	 * few metres; with no calibre, by its weight. */
	inline const char* Shell(const std::string& What, double CalibreMm, bool bOn)
	{
		if (!bOn)
		{
			return What == "heavy" ? "bomb500" : What == "medium" ? "bomb250" : What == "small" ? "how105" : "how150";
		}
		if (CalibreMm > 0.0 && CalibreMm < 60.0) return "light";
		if (What == "small") return "sea_small";
		if (CalibreMm >= 420.0) return "sea_heavy18";
		if (CalibreMm >= 330.0) return "sea_heavy";
		if (CalibreMm >= 250.0) return "sea_heavy11";
		if (CalibreMm >= 170.0) return "sea_medium";
		if (CalibreMm >= 115.0) return "sea_light";
		if (CalibreMm >= 60.0) return "sea_small";
		return What == "heavy" ? "sea_heavy" : What == "medium" ? "sea_medium" : "sea_light";
	}

	/** A bomb's near miss: "bomb250" a dive bomber's; "bomb60" the small wing bombs beside a dive bomber's hit and every
	 * level bomber's miss (SeaShow.cpp's B5.4 and B5.5), about a 5 to 6 inch shell's column; any other (a torpedo plane's
	 * drop that misses) the 105 mm shell's, on or off. */
	inline const char* NearMiss(const std::string& What, bool bOn)
	{
		if (!bOn)
		{
			return What == "bomb250" ? "bomb250" : "how105";
		}
		return What == "bomb250" ? "sea_bomb250" : What == "bomb60" ? "sea_light" : "how105";
	}

	/** The column a shell's hit throws beside her (AAirStage::Hit's ColumnRow): the same row its miss would throw. Strike:
	 * the show's "shell_heavy", "shell_medium" or "shell_light"; any other strike, or off, none: the stage's own row for the
	 * strike (Columns, below), or her look's as before. */
	inline std::string HitColumn(const std::string& Strike, double CalibreMm, bool bOn)
	{
		return bOn && Strike.rfind("shell_", 0) == 0 ? std::string(Shell(Strike.substr(6), CalibreMm, true)) : std::string();
	}

	/** What falls into the sea of an air battle whose columns of water are filmed (AIR-SCENE.md item 160): "bomb", by its
	 * weight in kilograms; "wall", a ship's 5-inch shell fired into the water before torpedo planes; anything else an
	 * aircraft or a piece of one, by its span in metres. Empty: too small for a column that stands, or an aircraft put down
	 * on the water under control ("ditch"): the few metres of spray it has always thrown. */
	inline std::string InTheAir(const std::string& What, double Size)
	{
		if (What == "bomb") return Size >= 500.0 ? "sea_heavy11" : "sea_bomb250";
		if (What == "wall") return Shell("light", 127.0, true);
		if (What == "ditch" || !(Size >= 8.0)) return std::string();
		return Size >= 18.0 ? "sea_medium" : "sea_light";
	}

	/** The columns the stage throws beside a ship, by strike (AAirStage::SetColumnRows): with the splashes on, a dive
	 * bomber's 250 kg sea_bomb250, a level bomber's heavier bomb and an exploding magazine sea_heavy, a shell's by its
	 * weight; with the torpedo's column on, a torpedo's sea_torpedo. Both off: none, and every look keeps its own row. */
	inline std::vector<std::pair<std::string, std::string>> Columns(bool bSplashes, bool bTorpedo)
	{
		std::vector<std::pair<std::string, std::string>> Rows;
		if (bSplashes)
		{
			Rows = { { "dive", "sea_bomb250" }, { "bomb", "sea_bomb250" }, { "level", "sea_heavy" }, { "magazine", "sea_heavy" },
				{ "shell_heavy", "sea_heavy" }, { "shell_medium", "sea_medium" }, { "shell_light", "sea_light" } };
		}
		if (bTorpedo)
		{
			Rows.push_back({ "torpedo", "sea_torpedo" });
		}
		return Rows;
	}
}
