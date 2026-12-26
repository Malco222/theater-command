#pragma once

#include "Battle/FleetWake.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ShipDecks
{
	struct Grid;
}

/**
 * THE SEA CLOSING OVER A SHIP (the row "sinkfoam", 26 December 2026; Battle/HULL-SEA.md, "Ships that go down"), in plain C++20
 * with no engine (Tools/hull_sea tests it, Tools/fleet_sea draws it).
 *
 * A ship that goes down did so through a sheet of glass: the level sea cut her hull, her decks and her funnels in one line as
 * if ruled. Where the sea really comes over a ship it is torn white, heaves and pours, and the foam lies there for a while
 * after she is gone.
 *
 * Her skin (her sides, decks, houses and bottom) is read once, as points, off the model she is drawn with (ShipDecks). As she
 * goes down each step finds the points the sea has just reached, wherever they are and however she lies, whole or in two parts,
 * and there the water is thrown white, the whiter the faster it comes; it spreads, tears and fades on a net that lies on the
 * sea round her. Both seas draw it (SeaFoam::Lay, FleetWake::Window).
 *
 * Most run on for a while as they go down, and the bow wave that is drawn with a ship's wake is an upright ship's: it falls away
 * as she leans or breaks. In its place what of her faces ahead, wherever that now meets the sea, pushes water before it.
 *
 * Places are the board's: metres, X east, Y north. Numbers marked [EST] were chosen by eye on the cloud's pictures.
 */
namespace SeaClosing
{
	/** Points of her skin about a metre apart, in her own frame: ahead of her middle, to starboard, over her waterline (metres). */
	struct Skin
	{
		std::vector<float> Ahead, Right, Up;
		std::vector<float> FacesAhead, FacesRight, FacesUp; // which way each faces (its length 1)
		double Long = 0.0, Out = 0.0; // how long she is, and how far her sides stand out from her middle line
		bool Good() const { return !Ahead.empty(); }
	};
	/** Of: her decks and sides (metres, her bow toward -X, her right hand at -Y, up from her waterline). */
	void Take(const ShipDecks::Grid& Of, Skin& Out);

	/** How she, or a part of her, lies: where the middle of her waterline is (east, north, over the sea) and the unit ways that are
	 * ahead, to starboard and up to her, told the same. */
	struct Lie
	{
		double At[3] = { 0.0, 0.0, 0.0 }, Ahead[3] = { 0.0, 1.0, 0.0 }, Right[3] = { 1.0, 0.0, 0.0 }, Up[3] = { 0.0, 0.0, 1.0 };
	};
	/** Now: she as a whole, or broken in two: what is ahead of Cut (metres ahead of her middle) lies as Fore. */
	struct Pose
	{
		Lie Rest, Fore;
		bool bBroken = false;
		double Cut = 0.0;
	};

	/** How much of the bow wave of her wake is gone from a ship that is lost as How says, Been seconds since: SeaShow's own reckoning
	 * (ShipOut::Wake; those that go down whole keep it as long as they have way on). */
	double Bares(const std::string& How, double Been);

	/** The water round one ship. */
	class Water
	{
	public:
		/** Goes on to Now (seconds of the battle's clock), her skin lying as Is, Been seconds since she began to go down, Bare of the
		 * bow wave of her wake gone from her (0: none, 1: all; Bares). Seen for the first time, or after a clock that ran back or on by
		 * more than a few seconds, it begins anew, with the foam that a while in that pose has made; none of it before she began. */
		void Step(double Now, const Skin& Hers, const Pose& Is, double Been = 60.0, double Bare = 0.0);
		/** The same when nothing of her is left to be seen: what lies there fades. */
		void Fade(double Now);
		/** Whether anything of it is to be seen. */
		bool Any() const { return bAny; }
		const FleetWake::Closing& Net() const { return Lies; }

	private:
		void Begin(const Skin& Hers, const Pose& Is);
		void Swing(const Pose& Is);
		void Follow(const Pose& Is);
		void Touch(const Skin& Hers, const Pose& Was, const Pose& Is, double Passed, double Bare);
		void Go(double Passed);
		void Throw(double From);
		FleetWake::Closing Lies;
		std::vector<float> Meets, Comes;  // where the sea meets her now, and how fast it comes up her there (metres a second)
		std::vector<float> Rams;          // how hard she pushes the sea before her there (0 to 1)
		std::vector<float> Spare, Before; // (room to work in)
		/** Water thrown up at her edge: where and when, how high it gets and how wide it is (metres). */
		struct Thrown
		{
			double X = 0.0, Y = 0.0, Born = 0.0;
			float Tall = 0.0f, Wide = 0.0f;
			uint32_t Seed = 0;
		};
		std::vector<Thrown> Flies;
		int GoneOn = 0, GoneOver = 0; // how many points the net has gone with her
		double Goes = 0.0;            // how fast she goes ahead (metres a second)
		Pose Last;
		double T = 0.0;
		bool bBegun = false, bAny = false;
	};
}
