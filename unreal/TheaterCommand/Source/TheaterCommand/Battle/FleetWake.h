#pragma once

#include <cstdint>
#include <memory>
#include <vector>

/**
 * WHAT THE SHIPS DO TO THE SEA (Brian, 23 December 2026: "lets make the water more real"): bow waves, the white water
 * along a hull, the churned water her screws leave, the arms of her wave, torpedo tracks, boils, the scars that shells leave and oil, in plain C++20
 * with no engine (Tools/fleet_sea tests and draws it).
 *
 * Until now each was a flat white strip laid on a flat sea. Here they are part of the water itself: they are painted into
 * a square picture laid over the sea (a Window), which the sea's material reads: how white the water is, how much old
 * foam lies in it, how smooth it is, its oil; and how high it stands, which lifts the sea's own points, so a bow wave is a
 * wave and a wake follows the swell. Two windows lie one in the other: a fine one round what the camera looks at, a broad
 * one far around.
 *
 * Nothing of a ship's is remembered between two pictures but her own path, so a window may be drawn for any moment, and a
 * run that skips on shows the wakes the ships made. Only to save work the long wakes astern, which hardly change from one
 * picture to the next, may be kept for up to half a second (Kept, Rota): a picture drawn over them is the one that would
 * have been drawn without. And a wake is not worked out point by point: along lines across her path, as close together as
 * what shows of it asks, and eased between two of them; what is wiped, halved and written goes by tiles that hold anything.
 *
 * Places are the board's: metres, X east, Y north. Numbers marked [EST] were chosen by eye on the cloud's pictures against
 * photographs' look.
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
	/** The sea at one side of a ship (Battle/HullSea works it out, with the row "hullsea"), at places evenly spaced from where her
	 * stem meets the water to her stern: how much higher it stands there than the sea round about (metres), and its foam. */
	inline constexpr int SidePlaces = 33;
	struct SideWash
	{
		float Up[SidePlaces] = {}, Fresh[SidePlaces] = {}, Old[SidePlaces] = {};
	};
	struct Ship
	{
		int Key = 0;
		double X = 0.0, Y = 0.0;         // her middle
		double AheadX = 0.0, AheadY = 1.0;
		double Long = 100.0, Beam = 10.0, Speed = 0.0, Made = 0.0;
		double Rake = -1.0;              // how far behind the tip of her deck her stem meets the water (metres; below 0 not told: StemAft)
		bool bUnderWay = true;           // (false: only her old wake is drawn)
		std::vector<Step> Path;          // oldest first
		std::vector<SideWash> Wash;      // none, or her port side's and her starboard's
		double Washes = 1.0;             // how much of that there is, 0 to 1 (it goes from a ship that is lost)
		bool bLow = false;               // what her bows throw up is drawn on her plating (Battle/HullWash): the wave she makes herself lies low
	};
	/** A ship's Rake, or where it is not told most warships' (a thirtieth of her length: 5.6 m on the 215 m battleship, 4.4 m on the
	 * 114 m destroyer; Japanese cruisers have half as much again, merchantmen a third of it). Her bow overhangs the water by so
	 * much, and foam that begins under the tip of her deck lies ahead of her. */
	double StemAft(const Ship& Of);
	/** How far aft of that place her stern is. */
	double SternAft(const Ship& Of);
	/** How far out from her side what the sea does against it fades (metres): how high it stands, by its square. */
	double WashOut(double Beam);
	/** How high her own wave stands X metres aft of her stem, seen from beside her: at her side, or on its crest a little way out
	 * where that is higher (metres). Of's Made and Speed are enough, with her size. */
	double SideRise(const Ship& Of, double X);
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
	/** What a column of water leaves in the sea when it falls back (a shell's, a bomb's, a torpedo's: the effects kit tells of each,
	 * TheaterFx::Battle::SeaFoamLeft): the white boil round its foot while it stands and falls, and then a pale scar of old foam that
	 * tears into rags and is gone after four times as long as its white lasted. */
	struct Scar
	{
		double X = 0.0, Y = 0.0, T = 0.0; // where, and when it was thrown up (the battle's seconds)
		double Reach = 10.0;              // how far out its foam comes (metres)
		double Down = 5.0, Lasts = 12.0;  // when its water is back in the sea, and how long its foam is white after that (seconds)
		bool bBoil = false;               // (no column: the water that heaves round a ship going down)
		int Seed = 0;
		double Ends() const { return T + Down + 4.0 * Lasts; }
	};

	/** A point of the oil that lies on the sea out of holed and sunken ships (Battle/SeaOil lays it, the same for both seas). */
	struct OilPoint
	{
		double X = 0.0, Y = 0.0;
		float Thick = 0.0f, Thin = 0.0f, Old = 0.0f; // 0 to 1: thick black oil, the thin sheen round it, how long it has lain
	};
	struct OilNet
	{
		std::vector<OilPoint> Points;
		std::vector<int32_t> Index; // three to a triangle; seen from above every one turns the same way
		void Clear()
		{
			Points.clear();
			Index.clear();
		}
	};
	/** The sea where it closes over a ship going down (the row "sinkfoam"; Battle/SeaClosing works it out): a net of points round
	 * her, Down rows along (WayX, WayY) from the corner (X, Y) by Over columns to the right of that way, Cell metres apart. At each
	 * how much new foam lies there and how much old (0 to 1), and how high the water heaves over the sea (metres). */
	struct Closing
	{
		double X = 0.0, Y = 0.0, WayX = 0.0, WayY = 1.0, Cell = 1.0;
		int Down = 0, Over = 0;
		std::vector<float> Fresh, Old, Up;
		/** And the water that stands up at her edge for a second and falls again: where, how high its top is now, how wide it is
		 * (metres), how white, and a number that makes it unlike the next. */
		struct Leap
		{
			double X = 0.0, Y = 0.0;
			float Up = 0.0f, Wide = 0.0f, White = 0.0f;
			uint32_t Seed = 0;
		};
		std::vector<Leap> Leaps;
	};
	struct Scene
	{
		double Now = 0.0;
		std::vector<Ship> Ships;
		std::vector<Track> Tracks;
		std::vector<Patch> Patches;
		std::vector<Scar> Scars;
		std::vector<Closing> Closings;
		OilNet Oil;
	};

	/** A ship at one place of her path: X metres aft of the tip of her deck, Age seconds since her stern passed it (0 beside her). */
	struct By
	{
		double Long = 100.0, Beam = 10.0, Speed = 10.0, Made = 1.0;
		double X = 0.0, Age = 0.0;
		double Rake = 0.0;  // how far behind that tip her stem meets the water
		double Point = 0.3; // how fine the picture is (metres a point)
	};
	/** All that holds across her path there, worked out once for the end of each stretch of it. */
	struct Lane
	{
		float X = 0, Hull = 0, Crest = 0, Reach = 0;                             // where her side and her bow wave's crest lie; past Reach only her wave's arms
		float Froth = 0, FrothIn = 1, FrothOut = 1, Wander = 0;                  // the breaking crest: how much, 1 / its widths, how far it strays
		float Spill = 0, Falls = 1, Torn = 0;                                    // its outer side: how white, how far down that the white runs (metres); how torn its white is
		float Swell = 0, SwellIn = 1, SwellOut = 1;                              // the wave under it (metres)
		float Wash = 0, Left = 0, LeftAt = 0, LeftIn = 1, LeftOut = 1;           // between it and her side; the thread it leaves
		float Side = 0, SideOut = 1, Along = 0, AlongOut = 1, Slick = 0;         // the white line along her, and her own wave there
		float Boil = 0, Net = 0, Rim = 0, Glass = 0, Half = 1, Soft = 1, Heap = 0, HeapOut = 1; // her screws' water
		float Clear3 = 1;                                                        // whether the picture is fine enough for a pattern of three metres
		float Roll = 0, Unit = 0, Fade = 0, Sternward = 0, Breaks = 0, Clear = 0, Widest = 1; // her arms and rollers
	};
	Lane LaneBy(const By& Her);
	/** Her half breadth at the water X metres aft of her stem, where that meets the water. */
	double HullHalf(double Long, double Beam, double X);
	/** How high her bow wave stands (metres), and where its crest runs, out from her middle line X metres aft of her stem. */
	double BowRise(double Speed, double Made);
	double BowCrest(double Long, double Beam, double X);

	class Kept;

	/** A ship's place in a kept picture (Kept): that holds her wake up to Along of her path, eased in over the last CutEase
	 * metres before it. */
	struct Cut
	{
		int Key = 0;
		double Along = 0.0;
	};
	constexpr double CutEase = 22.0;
	/** How a picture shares the ships' wakes with the kept ones. bKept: it is one itself, and holds what lies before First.
	 * Otherwise it is drawn over two, Share of the way from the first to the second, and holds the rest. */
	struct Parting
	{
		const std::vector<Cut>* First = nullptr;
		const std::vector<Cut>* Second = nullptr;
		double Share = 0.0;
		bool bKept = false;
	};

	class Window
	{
	public:
		/** Side: points a side (a power of two; of a kept picture, which has no smaller copies, any number). */
		explicit Window(int InSide);
		/** Draws the scene over a square Size metres a side round X, Y. */
		void Draw(const Scene& Of, double X, double Y, double InSize);

		/** The same in three steps, so that several hands can draw one picture: Begin, then Lay for bands of rows that do not
		 * overlap (each its own Strip, at the same time if need be), then Finish with all the strips. */
		struct Strip
		{
			int From = 0, To = 0;
			int Low[2] = { 0, 0 }, High[2] = { -1, -1 }; // the points touched, west and south to east and north
			bool bOil = false;                           // whether oil lies in it
			int Side = 0, Tiles = 0;                     // (the picture's points and tiles a side)
			std::vector<uint8_t> Dirty;                  // the tiles touched, row after row of the whole picture
			void Touch(int X0, int Y0, int X1, int Y1);
		};
		void Begin(double X, double Y, double InSize);
		void Lay(const Scene& Of, int From, int To, Strip& In, const Parting* Shared = nullptr);
		/** The kept wakes laid over a band's rows, after its Lay with the same two and the same share. */
		void LayKept(const Kept& First, const Kept& Second, double Share, Strip& In);
		void Finish(const Strip* Of, int Many);
		/** Finish without the bytes for the chip: all that a kept picture needs. */
		void Close(const Strip* Of, int Many);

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
		/** Level after level: four bytes a point (fresh, old, smooth, thick oil), four halves a point (slope east, slope north, up,
		 * the oil's sheen).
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
		bool bOiled = false; // (Oil and Sheen hold anything: most pictures have none, and are spared the work on them)
		std::vector<float> Fresh, Old, Smooth, Up, Oil, Sheen;
		static constexpr int Tile = 16; // (points a side: what is wiped, halved and written goes by tiles that hold anything)
		int Tiles = 32;
		std::vector<uint8_t> Dirty, Written; // (the tiles this picture touched; those of the bytes that are not empty)
		std::vector<float> Halved; // (Finish works in it)
		/** Each(Row, First, End) for every run of tiles set in Of, over its rows From to To. */
		template <class Do> void EachRun(const std::vector<uint8_t>& Of, int From, int To, Do&& Each) const;
		std::vector<uint8_t> MarkBytes;
		std::vector<uint16_t> ShapeHalves;

		void LayShip(const Ship& Of, double Now, Strip& Into, const Parting* Shared);
		void LayWash(const Ship& Of, Strip& Into);
		void LayTrack(const Track& Of, Strip& Into);
		void LayPatch(const Patch& Of, Strip& Into);
		void LayScar(const Scar& Of, double Now, Strip& Into);
		void LayClosing(const Closing& Of, Strip& Into);
		void LayOil(const OilNet& Of, Strip& Into);
	};

	/** A picture of the ships' older wakes only, a little wider than the window it is kept for, at one moment. */
	class Kept
	{
	public:
		explicit Kept(int Side) : Drawn(Side) {}
		/** Of: the ships at the moment it is for (Of.Now). */
		void Draw(const Scene& Of, double X, double Y, double Size);
		double At() const { return When; }
		const Window& Picture() const { return Drawn; }
		const std::vector<Cut>& Cuts() const { return Where; }
	private:
		Window Drawn;
		double When = 0.0;
		std::vector<Cut> Where;
	};

	/** The ships as they will be Lead seconds from Of.Now, if they hold their ways. */
	void Ahead(Scene& Of, double Lead);

	/**
	 * Whose turn it is among the kept pictures of a window. A window near a ship is drawn up to thirty times a second, and
	 * most of the work went into wakes hundreds of metres long that lie still in the water but for growing older (the Mac's
	 * runs of 24 December: from the battle's second minute on they kept two more of its eight cores busy, and the whole game
	 * slowed). So those are drawn twice a second (up to five times while the window glides or the battle is hurried on), always
	 * one picture ahead, and each picture in between eases from the one before it to the one after; only the water by the ships
	 * is drawn afresh.
	 *
	 * Whoever draws asks For() what a picture can be drawn over; and Next() whether a kept one is due, draws it whenever it
	 * suits (Job::Draw, on any thread), and hands it back with Done(). What For() gives stays as it is while it is held.
	 */
	class Rota
	{
	public:
		static constexpr double Quickest = 0.2, Slowest = 0.5; // (real seconds between two kept pictures)
		/** Side: the window's own points a side. */
		explicit Rota(int Side);
		struct Pair
		{
			std::shared_ptr<const Kept> First, Second;
			double Share = 0.0;
			bool Any() const { return First && Second; }
			Parting Shared() const { return Parting{ &First->Cuts(), &Second->Cuts(), Share, false }; }
		};
		/** For a picture of the moment Now, Size metres a side round X, Y. None: it is drawn whole. */
		Pair For(double Now, double X, double Y, double Size) const;
		struct Job
		{
			std::shared_ptr<Kept> Into[2]; // (the second only when a new row is begun)
			Scene Of[2];
			double X = 0.0, Y = 0.0, Size = 1.0;
			void Draw();
		};
		/** The next kept picture, when one is due; none while one is being drawn. Now: the battle's seconds; Rate: how many of
		 * them run in a real one; the window as it is asked for now (X, Y, Size) and how it moves (metres a real second); Of: the
		 * ships as they are. */
		std::shared_ptr<Job> Next(double Now, double Rate, double X, double Y, double Size, double MoveX, double MoveY, const Scene& Of);
		/** Whether Next would have one, so that the scene is laid out first. */
		bool Wants(double Now, double X, double Y, double Size) const;
		void Done(const std::shared_ptr<Job>& Made);
		bool IsDrawing() const { return bDrawing; }
		void Clear();
	private:
		int Points = 512, Side = 640;
		std::shared_ptr<Kept> All[5];
		std::shared_ptr<const Kept> First, Second, Third;
		bool bDrawing = false;
		std::shared_ptr<Kept> Free() const;
		bool Covers(const Kept& One, double X, double Y, double Size) const;
	};
}
