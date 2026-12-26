#pragma once

#include "Battle/FleetWake.h"

#include <map>
#include <string>
#include <vector>

/**
 * THE WATER A SHIP MAKES UNDER AN AIR BATTLE (AIR-SCENE.md item 196; the owner, 24 December 2026: "Make this the new go
 * forward standard on all graphicw"), in plain C++20 with no engine (Tools/air_show/air_wakes_test.cpp).
 *
 * The Mac's pictures of 25 December showed a carrier at Midway standing on the sea as if she were parked: no wave at her bow,
 * no white water along her, none behind her. The rules give a ship one place for the whole battle, for the bombs are aimed
 * at it, so she can't be moved. But all the ships of a fleet steer the same way at the same speed, and then nobody can tell
 * whether they go forward or the water goes past them: here the water does. Each ship keeps how far she would have come and
 * how fast she went, and lays her wake behind her by that; the foam runs aft along her and lies where she would have left it.
 *
 * A ship that is struck loses way, one that is lost loses all of it, and her wake dies away with it: the last of it runs out
 * astern and there is none after. How hurt a ship is, and whether she is lost, is the battle's; only her speed is made up here,
 * and nothing asks for it but the water. What the water looks like is Battle/SeaFoam's, the sea battles' own.
 */
namespace AirWakes
{
	/** Where a ship lies as she is drawn: her middle and the way her bow points (the board's metres, X east, Y north). */
	struct Berth
	{
		int Key = 0;
		double X = 0.0, Y = 0.0, AheadX = 0.0, AheadY = 1.0;
		double Long = 100.0, Beam = 12.0; // metres, at her waterline
	};

	/** The speed a ship of Class ("bb", "cv", "ca", "dd", "ss", "mv", "ag") keeps with her fleet under attack (metres a second). */
	double Steams(const std::string& Class);

	class Fleet
	{
	public:
		/** A ship of the fleet, who has steamed as she does since long before Now. A second time: nothing. */
		void Join(int Key, const std::string& Class, double Now);
		/** She is struck ("torpedo", "dive", "level", "bomb"): she loses some of her way, slowly, as so many tons do. */
		void Struck(int Key, const std::string& Strike);
		/** She is lost ("sink", "burn", "capsize", "explode", "break", "settle"): she loses all of it. */
		void Lost(int Key, const std::string& How);
		/** On to Now (the battle's seconds). Back in time, or on by more than two minutes: every ship as if she had always gone as
		 * she goes. */
		void Advance(double Now);
		/** How fast she goes (metres a second; 0 for a ship that is none of the fleet's). */
		double SpeedOf(int Key) const;
		/** How far she has come (metres; as far as she keeps count, so only what it grows by means anything). */
		double CameOf(int Key) const;
		bool Empty() const { return Ships.empty(); }
		/** The ships of the fleet that lie at At, as Battle/SeaFoam lays them. */
		void Lay(const std::vector<Berth>& At, FleetWake::Scene& Out) const;

	private:
		struct Mark
		{
			double Along = 0.0, T = 0.0, Speed = 0.0; // how far she had come there (metres), when, and how fast she went
		};
		struct Ship
		{
			double Full = 0.0;            // the speed she keeps, unhurt
			double Keeps = 1.0;           // the share of it that her hurts leave her
			double Loses = 35.0;          // how long she takes to lose two thirds of what she has to lose (seconds)
			double Speed = 0.0, Along = 0.0;
			std::vector<Mark> Path;       // oldest first
		};
		void Always(Ship& Her) const;

		std::map<int, Ship> Ships;
		double Clock = 0.0;
		bool bBegun = false;
	};
}
