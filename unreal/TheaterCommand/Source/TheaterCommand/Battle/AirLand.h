#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

/**
 * The ground under a raid over land with no stage (Bremen's first), painted as pictures, in plain C++ so that the
 * cloud test paints exactly what the game lays (Brian, 20 November 2026, on the Bremen film: "how do we make the ground
 * below look better?"; the art director on build 1778: the Bremen ground was one flat khaki and wants the map's paint,
 * the river and the town). It is the campaign's ground for every European raid, not one film's set: it reads only the
 * board (the aim, true north, the land and the great rivers, the month, the seed, the target's name) and, where the
 * book of town plans has the target (Content/Data/AirGround/towns.json), that town's plan; every other town is made up
 * from the same parts.
 *
 * Seen from 7 to 8 km up, a pixel of the screen is some 4 to 6 m of ground. So the ground is three pictures round the
 * aim (Frames): about 8 m a texel along the raid's way in, 24 m round that, 96 m out to the haze. What is laid:
 * - farmland: blocks of fields about a kilometre across, each cut into strips its own way (the regions share a
 *   general lie), in the month's colours (ploughed earth, winter green, stubble, pasture), with hedgerows or ditches on
 *   the blocks' sides and faint balks between the strips; farmsteads in their groves; meadows by the rivers;
 * - woods: whole blocks of plantation with straight edges, and larger forests from two-scale noise with rides cut
 *   through them, conifer and bare broadleaf mixed;
 * - villages on the roads, every one with its church, joined by country roads (some lined with trees) and the main
 *   roads out of the town;
 * - the river: its plan's course with meanders, embanked quays in the town, groynes outside it, bridges where the roads
 *   and railways cross, the harbour basins with their quays, sheds and ships;
 * - the town: the old town's crooked blocks and its spires (inside its ramparts' star-shaped moat where it had one),
 *   then the courtyard blocks of the newer town, rows of terraced houses, villas in gardens, allotments, the works with
 *   their halls, chimneys and gasometers, the railway yards' many tracks, parks and cemeteries, the airfield;
 * - the sea where the board has it, with a pale strip of shore.
 * Every roof, wood, hedge, spire and chimney has a height, and in the near picture each casts its shadow on what lies
 * on its far side from the sun (ShadeRows). In the coarser pictures what is smaller than a texel is laid as its
 * average, shadows included, so the far ground is the near ground seen from farther, not another ground.
 *
 * Places are board metres (x east on the board, y north on the board: the raid comes in from its south edge). Town
 * plans are in metres east and north of the aim by the compass (true north on the turned board is Place::North).
 */
namespace AirLand
{
	using Pt = std::pair<double, double>;

	/** What the battle gives. */
	struct Place
	{
		double AimX = 50000.0, AimY = 70000.0;
		/** True north on the turned board, a unit vector (the ticket's ground.north; none given: the board's own). */
		double NorthX = 0.0, NorthY = 1.0;
		/** The target province's country (plains, forest, hills, mountain, marsh, urban): it sets the woods and fields. */
		std::string Terrain = "plains";
		/** The target's name: its town plan, if the book has one. */
		std::string Name;
		int Month = 6;
		/** Where the target is on the earth, degrees north and east: the climate its country is painted in
		 * (Battle/AirLandClimate; south of the equator the other season). Not a number: northern Europe's, as before. */
		double Latitude = std::numeric_limits<double>::quiet_NaN(), Longitude = std::numeric_limits<double>::quiet_NaN();
		uint64_t Seed = 1;
		/** Toward the sun, board metres (x, y) and up (z); need not be a unit vector. */
		double SunX = 0.433, SunY = -0.75, SunZ = 0.5;
		/** The board's land (place.ground.land), rings; empty: land everywhere. */
		std::vector<std::vector<Pt>> Land;
		/** The board's great rivers (place.ground.rivers), lines. */
		std::vector<std::vector<Pt>> Rivers;
		/** The town on streets of its own, every block of it another (Battle/AirTownPlan; AIR-SCENE.md item 172). Off: as
		 * before, patterns of like houses that run on across each quarter. */
		bool bStreets = false;
		/** The country as it lies (Battle/AirLandCountry.inl; AIR-SCENE.md item 174): woods in stands, one soil under the fields,
		 * farms round their yards. Off: as before, each field and each wood one flat colour. */
		bool bCountry = false;
		/** Craters as they are torn, no two alike (Painter::Scar; AIR-SCENE.md item 195). Off: as before, every bomb one round
		 * dark spot in a ring. */
		bool bCraters = false;
		/** A harbour on the board's own coast (AIR-SCENE.md item 219): how far round the aim, in metres, its shore is followed
		 * closely (0: no harbour, all as before), and the quay's front from end to end. The made-up town then lies behind the
		 * quay, not round the aim, which is out in the bay; works and a goods yard stand along it. */
		double Bay = 0.0;
		Pt Quay[2] = {};
	};

	/** One picture: W by H texels Step metres apart over x from X0 and y from Y0. Row 0 is the north edge (y = Y0 + H * Step). */
	struct Frame
	{
		double X0 = 0.0, Y0 = 0.0, Step = 8.0;
		int W = 0, H = 0;
		/** Within Rim metres of its edge the picture is painted ever coarser, to RimStep metres a point at the edge itself:
		 * the step of the picture that carries on there, so that no line shows across the ground where a sharp picture
		 * gives way to a coarse one (the Mac's live raid of 23 December 2026, its picture 22). 0: sharp to its edge. */
		double Rim = 0.0, RimStep = 0.0;
		double X1() const { return X0 + W * Step; }
		double Y1() const { return Y0 + H * Step; }
		bool Holds(double X, double Y) const { return X >= X0 && X <= X1() && Y >= Y0 && Y <= Y1(); }
		/** The ground a point of the picture at (X, Y) is painted for, metres across: Step, more within Rim of its edge. */
		double StepAt(double X, double Y) const
		{
			if (Rim <= 0.0 || RimStep <= Step)
			{
				return Step;
			}
			const double In = std::min(std::min(X - X0, X1() - X), std::min(Y - Y0, Y1() - Y));
			const double Out = std::clamp(1.0 - In / Rim, 0.0, 1.0);
			return Step * std::pow(RimStep / Step, Out * Out * (3.0 - 2.0 * Out));
		}
	};

	/** The three pictures round the aim, finest first: each one's ground is drawn from it where no finer one holds it. */
	std::vector<Frame> Frames(const Place& P);

	/** The target's own quarter seen close: 4 km square round the aim at 2 m a point, laid over the first of Frames (its
	 * edges fall on that one's sheet's cells of 512 m, and are painted at that one's step). For the bomb aimer's sight and
	 * the look back at what burns (Battle/AirBattleTown.cpp; AIR-SCENE.md item 154). */
	Frame TownFrame(const Place& P);

	/**
	 * Toward the sun over a place at a time, a unit vector (board x, y and up z): Latitude in degrees north, Month 1..12
	 * (its middle day), Hour the local sun time (12 is noon), true north on the board (as Place's). For the scene's light
	 * over a raid with no stage: Bremen in December at half past twelve is some 13 degrees up, a little west of south.
	 */
	void SunAt(double Latitude, int Month, double Hour, double NorthX, double NorthY, double& X, double& Y, double& Z);

	/** What a painter laid, for the log and the test. */
	struct Tally
	{
		std::string Plan;      // the town plan's name, or "made" for a town made up
		int Villages = 0;
		int Links = 0;         // country roads between villages
		int Bridges = 0;       // roads and railways over a river wider than a ditch
		int Spires = 0;
		int Segments = 0;      // pieces of the lines (rivers, roads, railways)
		bool bCoast = false;   // the board has sea
		std::string Climate;   // the country it is painted as (AirLandClimate::Line)
		bool bCountry = false; // the country is painted as it lies (Place::bCountry)
		int Blocks = 0;        // of the town on its own streets (Place::bStreets), without the country's; 0: the older town
		int Squares = 0, Schools = 0, Factories = 0; // of those
	};

	/**
	 * A country as something laid over it asks for it (the take-off field, Battle/AirField): this painter's own, or a
	 * stage's land seen from close to (Battle/AirStageLand). Painting changes nothing it holds: any thread, any rows.
	 */
	class Country
	{
	public:
		Country() = default;
		virtual ~Country() = default;
		Country(const Country&) = delete;
		Country& operator=(const Country&) = delete;

		/** Texels [Col0, Col1) of one row of a picture, and their heights over the ground (Painter::PaintSpan). */
		virtual void PaintSpan(const Frame& F, int Row, int Col0, int Col1, uint8_t* Rgba, float* Heights) const = 0;
		/** Rows [Row0, Row1) darkened where something taller toward the sun shades them (Painter::ShadeRows). */
		virtual void ShadeRows(const Frame& F, int Row0, int Row1, uint8_t* Rgba, const float* Heights) const = 0;
		/** The season's plain grass (sRGB). */
		virtual void GrassInk(uint8_t Rgb[3]) const = 0;
	};

	/** The shadows of what a picture's heights say stands there: the sun's way along the ground (a unit vector on the board)
	 * and how much it climbs a metre. Painter::ShadeRows, and any other country's. */
	void CastShadows(const Frame& F, int Row0, int Row1, uint8_t* Rgba, const float* Heights, double SunDX, double SunDY, double TanSun);

	/** The effects kit's ground for a bomb bursting on what Painter::What says is there: "water" (the sea, a river: a column
	 * of water, and no crater), "town" (a town, a village: brick dust and gray smoke), "woods" or "earth". */
	const char* BurstsOn(int What);

	class Painter final : public Country
	{
	public:
		/** PlansJson: the book of town plans' text (empty: every town made up). Builds what every texel asks of. */
		Painter(const Place& P, const std::string& PlansJson);
		~Painter() override;

		/**
		 * Paints rows [Row0, Row1) of a picture: RGBA bytes (sRGB, alpha 255), and each texel's height over the ground
		 * in metres (Heights may be null; ShadeRows needs it). Rgba and Heights are the whole picture's (W * H). Any
		 * thread, any rows: nothing the painter holds is changed.
		 */
		void PaintRows(const Frame& F, int Row0, int Row1, uint8_t* Rgba, float* Heights) const;

		/** The same for texels [Col0, Col1) of one row: for a picture whose middle something else is laid over (Battle/AirField). */
		void PaintSpan(const Frame& F, int Row, int Col0, int Col1, uint8_t* Rgba, float* Heights) const override;

		/** Darkens rows [Row0, Row1) where something taller toward the sun shades them; every row's heights must be painted. */
		void ShadeRows(const Frame& F, int Row0, int Row1, uint8_t* Rgba, const float* Heights) const override;

		/** Whether a picture of this texel size gets shadows (the near and middle ones; the far one lays them in its averages). */
		static bool Shades(const Frame& F) { return F.Step <= 30.0; }

		/** A whole picture on this thread (the tests). */
		void Paint(const Frame& F, std::vector<uint8_t>& Rgba) const;

		/**
		 * A bomb's mark that stays (the scene's bomb burst on land): the texels of a picture round (X, Y) darkened to a
		 * crater and the fresh earth thrown round it. Pixels is the whole picture's, four bytes a texel, red first or,
		 * bBgra, blue first (Unreal's FColor). Returns the box of texels changed (X0, Y0, X1, Y1 inclusive; X0 > X1
		 * when nothing was).
		 */
		void Scar(const Frame& F, double X, double Y, double Kilograms, uint8_t* Pixels, bool bBgra, int Box[4]) const;

	private:
		void Crater(const Frame& F, double X, double Y, double Kilograms, uint8_t* Pixels, bool bBgra, int Box[4]) const;

	public:

		const Tally& Laid() const;

		/** The season's plain grass as the country is painted (sRGB), for ground laid over it (Battle/AirField). */
		void GrassInk(uint8_t Rgb[3]) const override;

		/** What is at a board point, for a bomb's burst (BurstsOn; about a microsecond) and the picture tests' measures: 0 sea, 1 fields, 2 woods, 3 river, 4 town, 5 old town, 6 village. */
		int What(double X, double Y) const;

	private:
		struct Impl;
		std::unique_ptr<Impl> Inner;
	};
}
