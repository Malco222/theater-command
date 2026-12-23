#pragma once

#include "Battle/Fates.h"

#include <cmath>

/**
 * The side a ship was struck on, as the stage draws her (the dramatic moments' item 10, part 1; the sea scene's -TheaterSeaTrueSide=1).
 *
 * A hit's look (Battle/Fates) draws the side she lists to, and the side its column of water rises on, from its own dial.
 * Under the switch the sea scene gives the side the torpedo or the shell truly struck her on, and her look is turned to it
 * after it was drawn, so she lists toward the hit: nothing is drawn again, the picker's dice and its memory are as they
 * were, and every other step of the look is as drawn.
 *
 * The side is worked out in the frame she is drawn in, never in the sea show's: the scene swaps the show's X and Y as it
 * draws them (ASeaBattle::World, WorldVector), and the stage lays her model, its bow toward its own -X, turned half round
 * onto her heading (AAirStage::Steer), so the show's starboard is her model's -Y. A list plus lowers her model's +Y side
 * (Fates::Hull's list is FRotator's roll). Engine-free: Tools/sea_show plays torpedoes from port and from starboard through
 * it in the frame the stage draws, and holds the side of her waterline that goes down to the side the torpedo struck.
 */
namespace ShipTrueSide
{
	/** The side of her hull a way points to, in the frame the stage draws her in (Unreal's: X ahead, Y to the right seen from
	 * above), her model turned YawDegrees about its up: +1 her model's +Y side, the side a list plus lowers, which is her port
	 * side; -1 her -Y side, her starboard; 0 a way along her, or none. */
	inline double OfWay(double YawDegrees, double WayX, double WayY)
	{
		const double Yaw = YawDegrees * (3.14159265358979323846 / 180.0);
		const double Across = -WayX * std::sin(Yaw) + WayY * std::cos(Yaw);
		return Across > 1e-9 ? 1.0 : Across < -1e-9 ? -1.0 : 0.0;
	}

	/** Her look turned to the side she was struck on (Side as OfWay gives it; 0 leaves the look as it was drawn): every step
	 * that names a side, a list's and a column's (B), and the look's "side" dial, which her other side-taking steps and her
	 * end's roll follow (FShipLooks::SideOf). Returns the steps it turned to the other side. */
	inline int Apply(Fates::Fate& Look, double Side)
	{
		if (Side == 0.0)
		{
			return 0;
		}
		const double To = Side < 0.0 ? -1.0 : 1.0;
		int Turned = 0;
		for (Fates::Beat& Step : Look.Beats)
		{
			if (Step.Do == "list" || Step.Do == "column")
			{
				// (a list's B of 0 lists her to +1, Fates::Hull; a column's is her flooding side, so it is turned too)
				Turned += (Step.B < 0.0) != (To < 0.0) ? 1 : 0;
				Step.B = To;
			}
		}
		const auto Dial = Look.Dials.find("side");
		if (Dial != Look.Dials.end())
		{
			Dial->second = To < 0.0 ? "-1" : "1";
		}
		return Turned;
	}
}
