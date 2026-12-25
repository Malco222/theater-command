#pragma once

#include "Battle/LoopMixer.h"

#include <string>
#include <utility>
#include <vector>

/**
 * The air of the campaign map (release 2, the row mapair): what is heard of the ground the camera looks at. The sea and
 * its surf, wind over open country, over snow and over sand, a town's works, a harbour, an army in camp, a goods train,
 * planes high over, rain, and the guns of a front. Twelve loops, every one made of real recordings (credits:
 * Content/Data/Score/CREDITS.md), soft under the map's music and softer still from high up.
 *
 * Plain C++ with no engine in it: the camera's surroundings are told by the map (CampaignMapAir.cpp), the levels are
 * worked out here, in the game and off the Mac alike (Tools/map_air). Brian's listening page works them out the same way.
 */
namespace MapAir
{
	enum Bed { Sea, Shore, Land, Snow, Desert, Town, Harbour, Front, Sky, Camp, Train, Rain, Beds };
	/** The loops' file names, in their order. */
	extern const char* const BedName[Beds];

	/** What lies round the place the camera looks at. Every number but the height runs from 0 to 1. */
	struct Around
	{
		/** The camera's distance from the ground it looks at, in the game's own units. */
		double Height = 10000.0;
		/** How much of the ground in earshot is water, sand, under snow, under rain, and under the haze (nothing is heard of that). */
		double Water = 0.0, Sand = 0.0, White = 0.0, Wet = 0.0, Hidden = 0.0;
		/** How near the nearest of each is (1: the camera looks at it; 0: out of earshot). */
		double Town = 0.0, Harbour = 0.0, Front = 0.0, Sky = 0.0, Camp = 0.0, Train = 0.0;
	};

	/** The numbers (score.json, "map"; these where it says nothing). */
	struct Rules
	{
		/** Each loop at its fullest, dB. */
		double FullDb[Beds] = {};
		/** The whole of it, dB, with the camera down at Low and up at High. */
		double LowDb = -10.0, HighDb = -20.0;
		double Low = 1800.0, High = 12000.0;
		/** At most this many loops at once: the loudest are kept. */
		int Most = 5;
		/** How much of what several loops add up to is taken off again: 0 none of it, 0.5 all. */
		double Hold = 0.35;
		/** How far round the camera's point things are heard, as a share of its height, and in the map's own measure at the least and the most. */
		double Reach = 0.2, ReachLeast = 14.0, ReachMost = 140.0;

		bool Read(const std::string& JsonText, std::string& OutError);
	};

	constexpr double Off = -200.0;
	/** Each loop's level for what is around, dB, the whole level in it (Off: silent). */
	void Levels(const Around& A, const Rules& R, double (&OutDb)[Beds]);

	/** How near a thing is, 0 to 1: Away from the camera's point, Size across itself (half), Reach the distance things are heard over. */
	double Near(double Away, double Size, double Reach);

	/** The ground in earshot is looked at in this many points, spread evenly over a round of radius 1. */
	constexpr int Points = 24;
	void PointAt(int Which, double& OutX, double& OutY);

	/** Mixes the loops: Tell from the game, Render on its sound thread. */
	class Mixer
	{
	public:
		Mixer();

		Rules R;
		/** Before the first Render. */
		bool SetBed(Bed Which, std::vector<uint8_t> Ogg, std::string& OutError) { return Loops.SetLoop(Which, std::move(Ogg), OutError); }
		void Tell(const Around& A);
		/** The whole level, 0 to 1 and over (the player's effects setting), reached in Seconds. */
		void SetLevel(float Gain, float Seconds) { Loops.SetLevel(Gain, Seconds); }
		void Render(float* Out, int Frames) { Loops.Render(Out, Frames); }
		float LevelOf(Bed Which) const { return Loops.LevelOf(Which); }

	private:
		LoopMixer Loops;
	};
}
