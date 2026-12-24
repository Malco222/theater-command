#pragma once
// A crew close to, wherever it is at work: the Mac's stills of a machine gun, a mortar or a gun and the men who serve her
// (LandBattle's placed eyes, "-TheaterLandEyes=mg/142/7"). An eye on a spot the cloud had worked out missed its team when
// the battle had gone another way since (24 December 2026: seven machine gun stills of an empty meadow). This one looks
// for a crew that is at work and stands by it. "drive" and "march" look for a vehicle or a section on the move over
// sloping ground instead, beside its way, and the eye turns with it (do wheels and boots keep to a field that rises and
// dips). No engine: Tools/land_hands plays it.

#include "Battle/LandEye.h"
#include "Battle/LandFeed.h"

#include <string>
#include <vector>

namespace LandCrewEye
{
	/** A weapon at work: her track in the recording, where she stands (the field's metres) and the way she points. */
	struct Post
	{
		int Track = -1;
		double X = 0.0, Y = 0.0, Facing = 0.0;
		/** How many of her crew are up beside her, whether she fired within the last ten seconds, and whether she stands in standing corn. */
		int Crew = 0;
		bool bFired = false, bInCorn = false;
		/** On the move ("drive", "march"): how fast, metres a second; 0 for a weapon at work. */
		double Pace = 0.0;
	};

	/** Whether a word names a weapon: "mg" and "mortar" (a support team's), "atgun" (an anti-tank battery's), "gun" (field artillery's), "lmg" (a rifle section's
	 * own gunner); "drive" (a tank or a lorry on the move) and "march" (a rifle section's leader on the move); each as it is, or one side's: "mg-att" the attacker's, "mg-def" the defender's. */
	bool Names(const std::string& What);

	/** Those of a kind at work at battle second T, the best to look at first: some of her crew up beside her, out of the standing corn, the most of her crew, one that has just fired. Of those on the move, all that move, out of the standing corn first. */
	std::vector<Post> AtWork(const LandFeed::Recording& Rec, const std::string& What, double T);

	/** Where the eye stands: metres from her, metres up from the ground, and degrees to the right of the way she points (Own: it picks). */
	struct Stand
	{
		static constexpr double Own = 1e9;
		double Far = 0.0, Up = 1.4, Turn = Own;
	};

	/**
	 * The first of them that an eye can look at from close by, nothing in between: from before her and to one side, else
	 * from beside her, else from behind. False where there is none. Of those on the move the one on the steepest ground,
	 * her way climbing or falling by Steep at least and by Bank at the most (more is a hedge's bank, not a rise); the eye stands square off the place she comes to in Ahead seconds.
	 */
	bool Beside(const LandEye::World& World, const std::vector<Post>& Posts, const Stand& From, Post& OutOn, LandPlay::Vec& OutEye, LandPlay::Vec& OutLook);

	constexpr double Steep = 0.04, Bank = 0.2, Ahead = 2.5;

	/** How much the ground climbs (above 0) or falls along her way under her, over a dozen metres. */
	double SlopeUnder(const LandEye::World& World, const Post& P);

	/** How far from her the eye stands where nobody says (a gun is longer than a mortar). */
	double FarFor(const std::string& What);
}
