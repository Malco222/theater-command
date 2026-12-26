#pragma once

// Vapor off the wingtips (AIR-SCENE.md item 216; the row "flyTipVapor"): two thin white lines behind an aircraft that pulls hard.
// Engine-free, as Battle/AirVapour is: the scene, the cloud's drawings and the test run this same code.
//
// The air that spills round a wing's tip spins, and the harder she pulls the faster: in its core the pressure falls, the air
// cools, and in damp air what water it holds shows. So it is seen in a hard turn or a pull-out alone, near a deck of cloud or
// under one long before it is in the dry air high above, from the very tip, thin as a rope, and it is gone within a second.
// It says in the picture what no picture said before: how hard he is turning.
// It is kept small on purpose, as the bombers' trails were made to be (the owner, 25 December 2026: "cool but kinda
// distracting"): nothing in an ordinary turn, nothing of aircraft far off.
//
// Its ribbons are Battle/AirVapour's own corners, drawn by the same mesh and the same material behind those trails.

#include "Battle/AirVapour.h"

#include <vector>

namespace AirTips
{
	using AirShow::Vec;

	/** The numbers, in metres and air seconds. */
	struct Look
	{
		double FromDamp = 3.6, FromDry = 5.2;    // the pull it begins at, g: in the dampest air, in the driest
		double Whole = 1.7;                      // and how many more until it is whole
		double SlowNone = 60.0, SlowWhole = 95.0; // too slow for it, metres a second; fast enough
		double CoverDry = 0.25, CoverDamp = 0.7; // the day's cloud cover, as AirVapour::Look has it
		double DeckNear = 300.0, DeckFar = 2200.0; // damp as at the deck so far above it, dry from so far
		double Life = 0.7;                       // how long a place of it is seen
		double Lay = 3.5;                        // a place every so many metres
		double Thin = 0.05, Wide = 0.42;         // half widths: at the tip, and as it goes
		double Ice = 0.34;                       // how much of it there is, of a trail as solid as a rope
		double Ease = 0.08;                      // the pull is read over so long: a frame's own jump is none
		double FarFrom = 420.0, FarNone = 800.0; // faded out by the eye's distance
		double NearNone = 1.2, NearWhole = 5.0;  // and close to the lens
		double Gap = 0.25;                       // a step of the clock longer than this is a cut: nothing is joined over it
		int MostQuads = 1500;
	};

	class Wisps
	{
	public:
		Look Is;

		/** The day: its cloud cover, 0 to 1, and its deck's base and top, metres (none: the same number twice). */
		void Begin(double Cover, double DeckBase, double DeckTop);
		void Clear();

		/** One aircraft as it is drawn now: where, which way, how fast. Told of every aircraft every frame, since the pull is read
		 * from how its way changes. True where its tips show something this frame, and are asked for (Lay). */
		bool Fly(int Key, double Now, const Vec& At, double Heading, double Pitch, double Bank, double Speed);
		/** The two wing tips of an aircraft Fly has just said yes to, in its own frame (forward, right, up), port first. */
		void Lay(int Key, const Vec Tips[2]);
		/** After the frame's aircraft: a line not flown on ends where it is and fades; what has faded goes. */
		void Step(double Now);

		/** Laid after what is in Out, four corners a quad as AirVapour::Trails::Build lays them, at most Room quads: how many. */
		int Build(double Now, const AirVapour::Eye& E, std::vector<AirVapour::Corner>& Out, int Room) const;

		/** How damp the air is at a height, 0 to 1; how much shows at a pull there, 0 to 1. */
		double DampAt(double Z) const;
		double FromAt(double Z) const;   // the pull it begins at there, g
		double Shows(double Pull, double Speed, double Z) const;
		/** The pull an aircraft was last read at, g (0 where it is not known). */
		double PullOf(int Key) const;
		int Places() const;

	private:
		struct Place
		{
			Vec At, Way;
			double Born = 0.0;
			float Along = 0.0f, Strength = 0.0f;
			bool bFirst = false;          // a line begins here: not joined to an older one that still fades
		};
		struct Craft
		{
			int Key = 0;
			double Seen = -1.0, Pull = 0.0;
			Vec Vel;
			bool bPull = false;           // the pull has been read
			bool bLive = false;           // laying now
			Vec At, Ahead, Right, Up;     // as drawn this frame, while it lays
			float Shown = 0.0f;           // and how much shows
			float Along = 0.0f, Seed = 0.0f;
			std::vector<Place> P[2];      // old to new, port and starboard; while it lays, the last is where the tip is now
		};
		Craft& Of(int Key);

		std::vector<Craft> All;           // by key
		double Damp = 0.5, Base = 0.0, Top = 0.0;
	};
}
