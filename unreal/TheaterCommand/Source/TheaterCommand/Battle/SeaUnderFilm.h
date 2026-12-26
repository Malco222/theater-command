#pragma once

#include "Battle/ConvoyLooksCore.h"

#include <cstdint>
#include <string>
#include <vector>

/**
 * UNDER THE SEA, AS A FILM SHOWS IT (the owner, 26 December 2026: "views of submarines underwater attacking as well as
 * depth charges"; the row "seaunder"): what the ink of Battle/SeaUnderInk.inl has to be told, in plain C++ with no engine, so
 * that the game (Battle/SeaUnder) and the cloud's picture maker (Tools/sea_under/look.cpp) tell it the same. The two pictures
 * it reads, painted once as the game starts; the numbers of a frame; the clouds of bubbles that torpedoes, screws, bursts and
 * dying boats leave in the water; and a torpedo's own shape.
 *
 * Places are board metres, x east, y north, z up from the sea, as the show's are; headings degrees clockwise from north.
 */
namespace SeaUnderFilm
{
	using ConvoyLook::P3;

	struct Four { float X = 0.0f, Y = 0.0f, Z = 0.0f, W = 0.0f; };

	/** The pictures' sides in points. */
	inline constexpr int NetSide = 512, FuzzSide = 256, CloudsMost = 32;
	/** How far this water lets the eye see by day and by night (metres, five in the hundred left), and its ripples (SeaUnder's
	 * SeeDay and SeeNight are November's): what the pictures shown to the owner on 26 December were drawn with. */
	inline constexpr double SeeDay = 100.0, SeeNight = 78.0, Ripples = 2.0;
	/** The light that a filmed night has under the water, against a clear day's. */
	inline constexpr double MoonLight = 0.85, DuskLight = 0.72;

	/**
	 * The net of light that the sun throws through a rippled face, four numbers a point (Side by Side, it repeats): red the
	 * sharp lines a few metres down, green the broad ones farther down, blue and alpha how the face itself leans (east, north;
	 * a half is level). True ones: rays sent down through a face of forty waves and caught on a floor. Red and green are a quarter of the light, 1/4 in the mean.
	 */
	void MakeNets(int Side, std::vector<uint8_t>& OutRgba);
	/** What the clouds' tatters and the shafts are cut from (it repeats): red billows, green single bubbles, blue the shafts'
	 * patches (0 most of it, bright in places), alpha fine grain. */
	void MakeFuzz(int Side, std::vector<uint8_t>& OutRgba);

	/** A hull that throws its shade down through the water; a ship on the face drives froth under her too. */
	struct Hull
	{
		P3 Mid;               // its middle: a boat's own, a ship's halfway down to her keel
		double Heading = 0.0, Long = 67.0, Beam = 6.2;
		double Foam = 0.0;    // 0 a boat below; up to 1 a ship on the face at full speed
	};
	struct Blow { P3 At; double Light = 0.0; };
	/** One cloud of bubbles: a tapered roll between two places. */
	struct Cloud
	{
		P3 A, B;
		double Ra = 1.0, Rb = 1.0;
		double Thick = 1.0;   // 0 to 1 and past it: how much of what is behind it hides
		double Luck = 0.0;    // its own tatters
		double Dark = 0.0;    // 0 froth, 1 oil
		double Beads = 0.5;   // how much of it is single bubbles
	};

	/** The day under the water, as the look has it. */
	struct Water
	{
		double See = 85.0, Daylight = 1.0, SunUp = 40.0, SunFrom = 200.0; // (degrees up over the sea, and from north round by east)
		double Ripples = 1.0; // the wind's
	};

	/** The ink's numbers for one frame, by its own names. */
	struct Numbers
	{
		Four Eye, Sun, Murk, Takes, Lain;
		Four HullA[4], HullB[4], Blows[3];
		std::vector<Four> Clouds; // CloudsMost by CloudsMost points, row after row: three rows are used
	};
	/** Lays them out for an eye at Eye. Hulls, blows and clouds: the nearest that the ink has room for are taken. */
	void Tell(const P3& Eye, double T, const Water& Day, const std::vector<Hull>& Hulls, const std::vector<Blow>& Blows, const std::vector<Cloud>& Clouds, Numbers& Out);

	// ---- What stirs the water. Since: seconds since it began; each adds its clouds (and its light) while it lasts.
	/** The air that drives a torpedo out of its tube, breaking out round the muzzle and climbing away. */
	void LayTubeAir(const P3& Muzzle, double Heading, double Since, double Luck, std::vector<Cloud>& Out);
	/** A running torpedo's own wake: its burnt gas, thin at the screws, widening and climbing as it is left. Ran: metres run. */
	void LayTrail(const P3& Tail, double Heading, double Ran, double Speed, double Luck, std::vector<Cloud>& Out);
	/** The water a hull's screws beat white behind her: Hard 0 to 1, Aside metres from her middle to each of two (0: she has one). */
	void LayScrews(const P3& Stern, double Heading, double Speed, double Hard, double Aside, double Luck, std::vector<Cloud>& Out);
	/** A charge that goes off below: the flash, the globe of gas that swells, falls in and swells again (as big and as fast as
	 * the depth and the weight make it), and the torn cloud that climbs from it. Charge: kilograms.
	 * Heads: how many torn heads of cloud stand out of its middle (up to 7: less far off, where nobody sees them). */
	void LayBurst(const P3& At, double Since, double Charge, double Luck, int Heads, std::vector<Cloud>& Out, std::vector<Blow>& OutBlows);
	/** A torpedo's hit in a ship's side, seen from below: the flash, the gas thrown out from her plates in heads and fingers and up
	 * through the face, the white that spreads there, the thrown water that comes crashing back down through it, the air and the
	 * oil that go on coming out of her. Off: the way out from her side; Fore: along her (both level, length 1). */
	void LayStrike(const P3& At, const P3& Off, const P3& Fore, double Since, double Charge, double Luck, std::vector<Cloud>& Out, std::vector<Blow>& OutBlows);
	/** The largest a globe of gas gets (metres), and how long it takes to swell and fall in again (seconds). */
	double GlobeOf(double Charge, double Depth);
	double BeatOf(double Charge, double Depth);

	/** One point of a shape: its place about the middle (x ahead, y to starboard, z up), its facing, its paint (linear). */
	struct Corner { P3 At, Facing; float R = 0.0f, G = 0.0f, B = 0.0f; };
	/** A torpedo, 7.2 m long and 53 cm across: a blunt warhead with its pistol, a steel body with its bands, four fins and two
	 * screws one behind the other, turned by Turn (degrees). Corners three a triangle, facing out. */
	inline constexpr double FishLong = 7.2, FishRound = 0.267;
	void MakeFish(double Turn, std::vector<Corner>& Out);
	/** A depth charge's drum, 0.71 m long and 0.46 m across, with its rims and its pistol's cap. */
	void MakeDrum(std::vector<Corner>& Out);
	/** A piece torn off a ship, some 1 m across (Which 0 to 2): a bent plate with a broken frame on it, a length of pipe, a hatch
	 * board. */
	void MakeScrap(int Which, std::vector<Corner>& Out);
}
