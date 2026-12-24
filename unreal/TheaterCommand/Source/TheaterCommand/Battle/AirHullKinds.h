#pragma once

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

#include "Battle/AirGrit.h"
#include "Battle/AirHullOwn.h"

/**
 * Painted sheets for any aircraft (AIR-SCENE.md item 120, "Any other aircraft"; Brian, 23 December 2026: "make sure all the
 * planes have the same level of detail and glass cockpits"). The new B-17 wears painted pictures on her skin and glass you see
 * her crew through; this is what lets every other aircraft wear them too, a type at a time, as its sheets are painted.
 *
 * A type is painted when Content/Models/Hull/<Kind>.hull is there (AirHullPack's layout, Kind the name of the file it flies as:
 * "MustangBare", "Bf109", "DauntlessFine") with its sheets beside it, <Kind>_A_Colour, _A_Normal and _A_Finish, and a second
 * sheet, B, where it has one. One nation's own colours: <Kind>_A_Colour_<NATION>. Nothing here names the B-17, whose own code is
 * AirBattleHull.inl's; Battle/AirBattleSkins.inl hangs the others. Plain C++, so that the cloud test
 * (Tools/air_show/air_hull_test.cpp) reads what the game reads.
 */
namespace AirHullKinds
{
	/** How a type's skin throws light back, AirHull::FLook's five: no part of it smoother than Floor (0 a mirror, 1 chalk), Spec
	 * how much light its paint throws straight back, Tone its paint as painted at 1, and of what is laid over it, its stars and
	 * letters, Marks how white and Through how much of the sheets' dirt shows on them. */
	struct Finish
	{
		float Floor, Spec, Tone, Marks, Through;
	};
	/** The new B-17's, worn army paint (Brian: "they look great but to shiny"), and every type's that Finishes does not name. */
	inline constexpr Finish Paint = { 0.62f, 0.12f, 1.0f, 0.68f, 1.0f };
	/** Bare metal that has flown: it still mirrors the sky, dully. */
	inline constexpr Finish Metal = { 0.40f, 0.20f, 1.0f, 0.68f, 1.0f };
	struct Named
	{
		const char* Kind;
		Finish Of;
	};
	inline constexpr Named Finishes[] = { { "MustangBare", Metal } };
	inline Finish FinishOf(const std::string& Kind)
	{
		for (const Named& Each : Finishes)
		{
			if (Kind == Each.Kind) return Each.Of;
		}
		return Paint;
	}

	/** Which of AirHullOwn::DirtOf's looks an aircraft wears, by the share of the dirt she flies with (AirGrit::OwnOf), so that
	 * her sheets close to and her far shape, dirtied by the row flyPlaneGrit in that same share, are one machine: 0 the most worn
	 * of them, 1 the freshest, 2 sooty engines on a skin wiped down, 3 and 4 between. All of them the B-17s' own, so that a sky of
	 * both is one war: one paint, as light as one another within a twentieth. */
	inline constexpr int LookOf[AirGrit::OwnMany] = { 2, 5, 11, 0, 3 };
	inline const AirHullOwn::Dirt& DirtOf(int Share) { return AirHullOwn::DirtOf[LookOf[AirGrit::OwnIn(Share)]]; }

	/** The number on a painted aircraft's side, by her own in the battle (AIR-SCENE.md item 138; Brian, 23 December 2026: "i want
	 * the individuality of each bomber to be shown"): 1 to 99, no two alike among any 99 that follow one another, and those
	 * who fly side by side far apart, for a squadron was not lined up by its numbers. */
	inline int NumberFor(int Key) { return 1 + (std::max(0, Key) % 99 * 37 + 11) % 99; }

	/** How far a body reaches to one side on the slant AirHullOwn::Across measures her by, metres, from its box: hers is 24, half
	 * as much again as half her span, and a fighter's as much by its own. */
	inline double HalfOf(const float (&Low)[3], const float (&High)[3])
	{
		return 1.5 * std::max({ 2.0, std::fabs(static_cast<double>(Low[1])), std::fabs(static_cast<double>(High[1])) });
	}
	/** M_AirHull's "HullRuns" for that reach: how many times the dirt comes and goes across it, each as many metres as on her
	 * (5.3 over her 48), and never less than once and a half, or a small one would only be darker on one side. */
	inline double RunsOf(double Half) { return std::max(1.5, 5.3 * Half / 24.0); }

	/** A sheet's asset, and its picture's name in Content/Models/Hull less the "T_" (Tools/build_content.py, hull_texture): Sheet
	 * "A" or "B", What "Colour", "Normal" or "Finish", Nation the one whose own it is, or none. */
	inline std::string SheetName(const std::string& Kind, const char* Sheet, const char* What, const std::string& Nation = std::string())
	{
		return "T_" + Kind + "_" + Sheet + "_" + What + (Nation.empty() ? std::string() : "_" + Nation);
	}

	/** Whether a file of that name may wear sheets: not one in a folder (the new B-17, whose code is her own) and not a stand-in
	 * drawn at another aircraft's size ("Fighter", "Bomber", "BomberFine"). */
	inline bool MayWear(const std::string& Kind)
	{
		return !Kind.empty() && Kind.find('/') == std::string::npos && Kind != "Fighter" && Kind != "Bomber" && Kind != "BomberFine";
	}

	/** A shape's key without its share of the row flyPlaneGrit's dirt ("|grit123"): a painted aircraft's near shape carries none
	 * of it, so what is laid on her skin is the same in every share and is laid once. */
	inline std::string LaidKey(const std::string& Shape)
	{
		const size_t At = Shape.find("|grit");
		if (At == std::string::npos) return Shape;
		size_t To = At + std::strlen("|grit");
		while (To < Shape.size() && Shape[To] != '|') ++To;
		return Shape.substr(0, At) + Shape.substr(To);
	}
}
