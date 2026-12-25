#pragma once

// The high bombers' trails (AIR-SCENE.md item 181; the row "flyGrandTrails"): what a formation at 25,000 feet writes
// across the sky. Engine-free, as the flight core is: the scene and the cloud's tests and drawings run this same code.
//
// The effects kit's own trail (item 64, VapourMove) is one strip a piece in a room of 2,000, made for a few fighters. A
// box of 48 four-engined bombers with kilometres of trail behind each would want tens of thousands of them. Here a trail is what
// it is in the air: a line of places its aircraft has been, and the ribbon is drawn through them. A place costs nothing
// until it is drawn, the old ones thin out, and the whole raid is one mesh of a few thousand quads.
//
// What it does, as the photographs of the winter of 1943 show it:
//  - it starts a wing's length or two behind each engine, not at it (the water has to freeze first), a thin line;
//  - within some 350 m the lines of each wing are drawn into that wing's tip vortex: four become two, side by side,
//    sinking slowly;
//  - then the two break up and run together into one broad, lumpy band, which spreads and goes ragged. In damp air it
//    hangs for a minute here, in dry air for half of one (in the winter of 1943 it could be hours);
//  - a fighter leaves one line, and it stays where he flew: his turns and climbs stand in the sky as curls.
// It is kept thinner than those photographs: a solid white behind each of 48 aircraft drew the eye off them (the owner, 25
// December 2026: "cool but kinda distracting"). Look::Ice, Crowd, Gap, GapFill and Ends are what calms it.
// It forms at the day's trail height only (AirFeed::TrailHeight, PlaneOut::Vapour), never lower, for bomber and fighter
// alike.

#include "Battle/AirShow.h"

#include <cstdint>
#include <vector>

namespace AirVapour
{
	using AirShow::Vec;

	/** The numbers, all in metres and air seconds. */
	struct Look
	{
		double LifeDry = 28.0, LifeDamp = 60.0;      // how long it hangs, by the day's cloud cover
		double CoverDry = 0.25, CoverDamp = 0.7;
		double LifeFighter = 0.45;                   // a fighter's one engine: a share of that
		double Ends = 0.12;                          // it thins out from this share of its life on
		double Gap = 55.0, GapFill = 320.0;          // clear air behind the engine, and the run over which it thickens
		double Ice = 0.18, IceFighter = 0.18;        // how much of it there is, of a trail as solid as a rope
		double Crowd = 12.0;                         // more bombers than this share the white of this many (Trails::Share)
		double Lay = 110.0, LayTurn = 8.0;           // a place every so many metres, or so many degrees of turn
		double RollStart = 0.6, RollEnd = 4.5;       // the engines' lines drawn into the tip's vortex
		double VortexOut = 0.39;                     // that vortex's place, as a share of the span from the middle
		double JoinStart = 4.0, JoinEnd = 13.0;      // the two run together into one band
		double Sink = 1.6, SinkFor = 70.0;           // metres a second down, dying away over so long
		double Thin = 1.35, Rolled = 5.0, Band = 13.0, BandOld = 74.0; // half widths: at the engine, rolled up, joined, old
		double Sway = 24.0, SwayBy = 110.0;          // how far an old band wanders off its line
		double NearNone = 7.0, NearWhole = 55.0;     // faded by the eye, so that none of it is ever a sheet over the lens
		double Beyond = 42000.0;                     // drawn out to here, fading over the last quarter
		double SeedFor = 1.0;                        // a raid met on its way has this share of its life behind it already
		double FineTo = 900.0;                       // the engines' lines told apart out to here
		double Coarse = 0.008;                       // places nearer to each other than this in the picture (radians) are one
		int MostQuads = 9000;
	};

	/** One that trailed the step before trails on, faintly, so far under the day's height (metres): flying at the height itself
	 * it would blink. */
	constexpr double HoldM = 150.0, HeldStrength = 0.05;

	/** One corner of the mesh. Side and Way let the drawing light the ribbon as a round thing. */
	struct Corner
	{
		Vec At;
		Vec Side;               // across the ribbon, toward U = 1
		Vec Way;                // along it, the way it was flown
		float U = 0.0f, V = 0.0f; // across, -1 to 1; along, in metres from the trail's own start (its lumps lie still in the air)
		float Thick = 0.0f;     // how much ice the eye looks through at the ribbon's middle: 1 is nearly solid white
		float Old = 0.0f;       // 0 fresh and hard-edged, 1 old and torn
		float Seed = 0.0f;      // 0 to 1, this strand's own
	};

	struct Eye
	{
		Vec At, Forward, Right, Up;
		double HalfAcross = 0.6, HalfUp = 0.35; // tangents of the half angles
	};

	/** The sheet of lumps every ribbon is torn by (Battle/AirVapourChip.inl): SheetWide by SheetLong dots, four bytes a dot,
	 * running on without a seam both ways; SheetMetres of trail to its length. Made by arithmetic alone, once a run. */
	constexpr int SheetWide = 256, SheetLong = 1024;
	constexpr double SheetMetres = 640.0;
	void MakeSheet(std::vector<uint8_t>& Rgba);

	/** The eight numbers a corner carries to its dots (the chip's Ribbon and Light): Base is its quad's own whole number of
	 * sheet lengths (BaseOf one of its older corners), taken off so that the place along stays within half a length of
	 * nothing there: the graphics chip is sent it in half precision. Sun: the way toward it. */
	double BaseOf(const Corner& Older);
	void Numbers(const Corner& C, double Base, const Vec& EyeAt, const Vec& Sun, float Out[8]);

	class Trails
	{
	public:
		Look Is;

		/** Cover: the day's cloud, 0 to 1 (damp air keeps a trail). Wind: the clouds' own, which carries the trail as well. */
		void Begin(double Cover, const Vec& InWind);
		void Clear();

		/** One aircraft that is trailing now: its engines in its own frame (forward, right, up), the live ones only.
		 * bEnRoute: it was flying so before the scene began, level and straight, and has its trail behind it already. */
		void Fly(int Key, double Now, const Vec& At, double Heading, double Pitch, double Bank, double Speed, double Span,
			const Vec* Engines, int EngineCount, double Strength, bool bFighter, bool bEnRoute);
		/** After the frame's aircraft: a trail not flown on this frame ends where it is and hangs; what has lived goes. */
		void Step(double Now);

		/** The mesh for this eye, far to near. Four corners a quad: old left, old right, new right, new left. */
		int Build(double Now, const Eye& E);
		const std::vector<Corner>& Corners() const { return Out; }

		int Count() const { return static_cast<int>(Lines.size()); }
		int Places() const;
		double Life() const { return LifeS; }
		/** What each bomber's trail has of a lone one's: by their number the white of the sky would grow till the aircraft are
		 * lost in it. Eased, as they come and go. */
		double Share() const { return ShareNow; }

	private:
		struct Place
		{
			Vec At, Right, Up, Way;
			double Born = 0.0;
			float Along = 0.0f, Strength = 0.0f;
		};
		struct Line
		{
			int Key = 0;
			std::vector<Place> P;       // old to new
			Place Head;                 // where the aircraft is this frame
			bool bLive = false, bFlown = false, bFighter = false;
			double Life = 60.0, Span = 12.0, Ended = -1.0;
			int Engines = 0;
			Vec Engine[4];
			float Seed = 0.0f;
			double ThinnedAt = 0.0;
		};
		struct Strip
		{
			double Deep = 0.0;
			int First = 0, Quads = 0;
		};

		void Ribbon(const Line& L, double Now, const Eye& E, int Strand);
		Vec Middle(const Line& L, const Place& P, double Age, int Strand) const;
		void Thin(Line& L, double Now) const;
		bool Outside(const Line& L, double Now, const Eye& E) const;

		std::vector<Line> Lines;
		std::vector<Corner> Out, Raw;
		std::vector<Strip> Strips;
		Vec Wind;
		double LifeS = 120.0, Damp = 0.5, ShareNow = 1.0, ShareAt = -1.0;
	};
}
