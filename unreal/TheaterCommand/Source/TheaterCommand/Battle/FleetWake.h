#pragma once

#include <cstdint>
#include <vector>

/**
 * WHAT THE SHIPS DO TO THE SEA (Brian, 23 December 2026: "lets make the water more real"): bow waves, the white water
 * along a hull, the churned water her screws leave, the arms of her wave, torpedo tracks, boils and oil, in plain C++20
 * with no engine (Tools/fleet_sea tests and draws it).
 *
 * Until now each was a flat white strip laid on a flat sea. Here they are part of the water itself: they are painted into
 * a square picture laid over the sea (a Window), which the sea's material reads: how white the water is, how much old
 * foam lies in it, how smooth it is, its oil; and how high it stands, which lifts the sea's own points, so a bow wave is a
 * wave and a wake follows the swell. Two windows lie one in the other: a fine one round what the camera looks at, a broad
 * one far around.
 *
 * Nothing is remembered between two pictures but the ships' own paths, so a window may be drawn for any moment, and a
 * run that skips on shows the wakes the ships made. Places are the board's: metres, X east, Y north. Numbers marked
 * [EST] were chosen by eye on the cloud's pictures against photographs' look.
 */
namespace FleetWake
{
	/** A point of a ship's path: where her stern was. */
	struct Step
	{
		double X = 0.0, Y = 0.0;
		double T = 0.0;     // when (the battle's seconds)
		double Along = 0.0; // how far she had come (metres)
		double Made = 1.0;  // how much wake she made there, 0 to 1
		double Speed = 0.0; // metres a second
	};
	struct Ship
	{
		int Key = 0;
		double X = 0.0, Y = 0.0;         // her middle
		double AheadX = 0.0, AheadY = 1.0;
		double Long = 100.0, Beam = 10.0, Speed = 0.0, Made = 0.0;
		bool bUnderWay = true;           // (false: only her old wake is drawn)
		std::vector<Step> Path;          // oldest first
	};
	/** A torpedo's track: from its (unseen) torpedo back. */
	struct Track
	{
		double HeadX = 0.0, HeadY = 0.0, WayX = 0.0, WayY = 1.0, Run = 0.0; // its way, and how long the streak is
		double Strong = 1.0, Along = 0.0;                                   // how far it has come
	};
	/** A ragged patch of water: an ellipse, A along (WayX, WayY) and B across. Hollow: how far in from its edge it is open
	 * (0 a full patch; 0.6 a ring over the outer two fifths). */
	struct Patch
	{
		double X = 0.0, Y = 0.0, WayX = 0.0, WayY = 1.0, A = 1.0, B = 1.0;
		double Fresh = 0.0, Old = 0.0, Smooth = 0.0, Oil = 0.0, Up = 0.0, Hollow = 0.0, Ragged = 0.25;
		int Seed = 0;
	};
	/** A patch made the oil that burns under flames: they stand on an oval of the half axes (Ax, Ay) and (Bx, By), metres on
	 * the board, and the oil reaches a little further. Much: how far it has spread (0 to 1). */
	void UnderFlames(Patch& Oil, double Ax, double Ay, double Bx, double By, double Much);
	struct Scene
	{
		double Now = 0.0;
		std::vector<Ship> Ships;
		std::vector<Track> Tracks;
		std::vector<Patch> Patches;
	};

	/** What the water is at a place by a ship. */
	struct Water
	{
		float Fresh = 0.0f, Old = 0.0f, Smooth = 0.0f, Up = 0.0f;
	};
	/** A ship at one place of her path: X metres aft of her stem, Age seconds since her stern passed it (0 beside her). */
	struct By
	{
		double Long = 100.0, Beam = 10.0, Speed = 10.0, Made = 1.0;
		double X = 0.0, Age = 0.0;
		double Point = 0.3; // how fine the picture is (metres a point)
		double Along = 0.0; // the place's own point of her path (metres), so that its pattern stays with the water
		int Seed = 0;
	};
	/** All that holds across her path there, worked out once for the end of each stretch of it. */
	struct Lane
	{
		float X = 0, Hull = 0, Crest = 0, Reach = 0;                             // where her side and her bow wave's crest lie; past Reach only her wave's arms
		float Froth = 0, FrothIn = 1, FrothOut = 1, Wander = 0;                  // the breaking crest: how much, 1 / its widths, how far it strays
		float Swell = 0, SwellIn = 1, SwellOut = 1;                              // the wave under it (metres)
		float Wash = 0, Left = 0, LeftAt = 0, LeftIn = 1, LeftOut = 1;           // between it and her side; the thread it leaves
		float Side = 0, SideOut = 1, Along = 0, AlongOut = 1, Slick = 0;         // the white line along her, and her own wave there
		float Boil = 0, Net = 0, Rim = 0, Glass = 0, Half = 1, Soft = 1, Heap = 0, HeapOut = 1; // her screws' water
		float Ragged[2] = { 0.5f, 0.5f }, Longer[2] = { 0.5f, 0.5f }, Broader[2] = { 0.5f, 0.5f }; // 0 to 1 along her path, to port and to starboard
		float Clear3 = 1;                                                        // whether the picture is fine enough for a pattern of three metres
		float Roll = 0, Unit = 0, Fade = 0, Sternward = 0, Breaks = 0, Clear = 0, Widest = 1; // her arms and rollers
	};
	Lane LaneBy(const By& Her);
	/** The water between two such, Share of the way (0 to 1) from First to Second. Off: metres from her path (starboard positive). Along: the place's own point of her path (metres), so that its
	 * pattern stays with the water. */
	Water WaterIn(const Lane& First, const Lane& Second, float Share, float Off, float Along, int Seed);
	/** Her half breadth at the water X metres aft of her stem. */
	double HullHalf(double Long, double Beam, double X);
	/** How high her bow wave stands (metres), and where its crest runs, out from her middle line X metres aft of her stem. */
	double BowRise(double Speed, double Made);
	double BowCrest(double Long, double Beam, double X);

	class Window
	{
	public:
		/** Side: points a side (a power of two). */
		explicit Window(int InSide);
		/** Draws the scene over a square Size metres a side round X, Y. */
		void Draw(const Scene& Of, double X, double Y, double InSize);

		/** The same in three steps, so that several hands can draw one picture: Begin, then Lay for bands of rows that do not
		 * overlap (each its own Strip, at the same time if need be), then Finish with all the strips. */
		struct Strip
		{
			int From = 0, To = 0;
			int Low[2] = { 0, 0 }, High[2] = { -1, -1 }; // the points touched, west and south to east and north
			void Touch(int X0, int Y0, int X1, int Y1);
		};
		void Begin(double X, double Y, double InSize);
		void Lay(const Scene& Of, int From, int To, Strip& In);
		void Finish(const Strip* Of, int Many);

		int Side() const { return Points; }
		int Levels() const { return Deep; }
		double MiddleX() const { return Mx; }
		double MiddleY() const { return My; }
		double Size() const { return Across; }
		bool Any() const { return bAny; }
		/** The part of the picture that is not empty: its first and last points, west and south, east and north (none when !Any()). On
		 * whole sixteens, so that the smaller copies' part is the same one halved. */
		void Part(int (&First)[2], int (&Last)[2]) const
		{
			for (int K = 0; K < 2; ++K)
			{
				First[K] = Filled[0][K];
				Last[K] = Filled[1][K];
			}
		}
		/** Level after level: four bytes a point (fresh, old, smooth, oil), four halves a point (slope east, slope north, up, 0).
		 * A row runs east, the first row the south edge. */
		const std::vector<uint8_t>& Marks() const { return MarkBytes; }
		const std::vector<uint16_t>& Shapes() const { return ShapeHalves; }
		/** How high the wakes lift the water at a place (metres; 0 outside). */
		double UpAt(double X, double Y) const;

	private:
		int Points = 512, Deep = 10;
		double Mx = 0.0, My = 0.0, Across = 1.0, Cell = 1.0;
		bool bAny = false;
		int Low[2] = { 0, 0 }, High[2] = { -1, -1 }; // the points touched, west and south to east and north
		int Filled[2][2] = { { 0, 0 }, { -1, -1 } }; // (Part)
		std::vector<float> Fresh, Old, Smooth, Oil, Up;
		std::vector<float> Halved; // (Finish works in it)
		std::vector<uint8_t> MarkBytes;
		std::vector<uint16_t> ShapeHalves;

		void LayShip(const Ship& Of, double Now, Strip& Into);
		void LayTrack(const Track& Of, Strip& Into);
		void LayPatch(const Patch& Of, Strip& Into);
	};
}
