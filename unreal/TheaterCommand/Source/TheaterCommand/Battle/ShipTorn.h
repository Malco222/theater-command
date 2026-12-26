#pragma once

#include <algorithm>
#include <cmath>

/**
 * A ship torn in two where her magazine went up (the row "seastruck"; Battle/SEA-STRUCK.md, "A magazine"): how her two parts
 * lie, from the clock alone. No engine in it: the stage (AAirStage::MoveShip) lays the ship by it, Tools/fleet_sea/look.cpp
 * draws her by it, and Tools/sea_fire/sea_struck_test.cpp holds it to what it says here.
 *
 * As her people and the ships near her told it of the battlecruisers and battleships lost so: the short part, forward of the
 * magazine or abaft it, stands up on its torn end within a quarter of a minute and slides under; the long part floods at its
 * torn end, lifts its own end out of the water more slowly, lists, and follows. All of it is over in three quarters of a
 * minute. Each part turns about its torn end at the waterline, so that the wound goes under first and the two never part in
 * the air.
 */
namespace ShipTorn
{
	constexpr double Seconds = 44.0;  // (by then both are under)
	constexpr double Place = 0.25;    // (the magazine's place: this share of her length from amidships)

	struct Part
	{
		double Rise = 0.0;  // degrees: how far its whole end stands up out of the sea
		double Roll = 0.0;  // degrees, toward the side she lists to
		double Depth = 0.0; // metres: how deep its torn end has gone
	};

	inline double Ease(double X) { X = std::clamp(X, 0.0, 1.0); return X * X * (3.0 - 2.0 * X); }

	/** The part whose length is Long metres of a ship High metres from her waterline to her upperworks' top, T seconds after
	 * the blast. bShort: the short part. */
	inline Part Lies(double T, bool bShort, double Long, double High)
	{
		Part P;
		if (!(T > 0.0)) return P;
		const double Most = bShort ? 64.0 : 32.0;
		P.Rise = Most * (bShort ? Ease(T / 14.0) : Ease((T - 1.5) / 26.0));
		P.Roll = bShort ? 24.0 * Ease(T / 15.0) : 15.0 * Ease((T - 1.0) / 28.0);
		// (its whole length under, as steep as it stands: slowly at first, then sliding)
		const double Down = Long * std::sin(Most * 3.14159265358979 / 180.0) + High + 4.0, From = bShort ? 4.0 : 11.0, For = (bShort ? 28.0 : Seconds) - From;
		const double Slide = std::clamp((T - From) / For, 0.0, 1.0);
		P.Depth = std::min(0.35 * High, 7.0) * Ease(T / (bShort ? 5.0 : 10.0)) + Down * Slide * Slide;
		return P;
	}

	/** The stretch of that part where the sea still breaks along it: From and To, metres along her from the torn end, for a
	 * keel Draught metres deep and a side Board metres high. What has slid under has no white water, nor what stands clear of
	 * the sea. Both Long: all of it is under. */
	inline void Awash(const Part& P, double Long, double Draught, double Board, double& From, double& To)
	{
		const double Up = std::sin(P.Rise * 3.14159265358979 / 180.0), Level = std::cos(P.Rise * 3.14159265358979 / 180.0);
		if (Up < 0.001)
		{
			From = P.Depth > Board ? Long : 0.0;
			To = Long;
			return;
		}
		From = std::clamp((P.Depth - Board * Level) / Up, 0.0, Long);
		To = std::clamp((P.Depth + Draught * Level) / Up, 0.0, Long);
	}

	/** Where that part's deck goes into the sea, which is where the smoke and the steam inside her come out: Off metres from
	 * the torn end's plumb line toward its whole end, and Over metres over the sea (the torn deck itself, until it is under).
	 * False once all of it is under. */
	inline bool Mouth(const Part& P, double Long, double Board, double& Off, double& Over)
	{
		const double Up = std::sin(P.Rise * 3.14159265358979 / 180.0), Level = std::cos(P.Rise * 3.14159265358979 / 180.0);
		double From = 0.0, To = 0.0;
		Awash(P, Long, 0.0, Board, From, To);
		Off = From * Level - Board * Up;
		Over = std::max(0.0, From * Up + Board * Level - P.Depth);
		return From < Long - 0.5;
	}
}
