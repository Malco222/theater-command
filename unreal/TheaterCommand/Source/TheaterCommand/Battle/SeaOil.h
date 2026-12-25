#pragma once

#include "Battle/FleetWake.h"
#include "Battle/SeaShow.h"

#include <cstdint>
#include <vector>

/**
 * OIL ON THE STAGE'S OWN SEA (the row "seaoil", 25 December 2026; the owner, of ships going down: "Or oil slicks"), in plain
 * C++20 with no engine (Tools/fleet_sea tests and draws it).
 *
 * A ship holed by a torpedo, a heavy shell or a bomb close aboard (SeaShow::OilLeak, recorded since November and drawn by
 * nobody) leaves a trail of fuel oil behind her: a dark band out of each side holed, that spreads and thins as it ages and
 * drifts off down the wind; where she lies still it makes a pool round her. And where a ship went down lies her slick
 * (SeaShow::SlickOut), which was a flat brown oval with a scalloped edge.
 *
 * What lies where is told apart from how it is drawn: TrailOf and OvalOf say where the oil is, how wide and how thick, for
 * whoever paints it (this sheet, or the real water's own picture, Battle/FleetWake); Trails holds them for every ship. Lay makes one net of points of it all;
 * the ink (Battle/SeaOilInk.inl, M_SeaOil) draws it out in streaks down the wind and smooths the small waves under it.
 *
 * Nothing is remembered between two pictures but the ships' own paths (FleetWake::Scene). Places are the board's: metres,
 * X east, Y north. Numbers marked [EST] were chosen by eye on the cloud's pictures against photographs' look.
 */
namespace SeaOil
{
	/** The wind over the board: the way it blows, times metres a second. Oil goes with it at three hundredths of its speed. */
	struct Wind
	{
		double X = 0.0, Y = 0.0;
	};
	constexpr double Goes = 0.03;
	/** How long a trail is kept (seconds), as long as a ship's path is; and from when on it goes. */
	constexpr double TrailLife = 240.0, TrailGoes = 150.0;

	/** One line across a ship's trail: a band of oil out of her port side [0] and one out of her starboard side [1]. */
	struct Row
	{
		double X = 0.0, Y = 0.0, Ox = 1.0, Oy = 0.0;             // on her way; the unit way to starboard
		double Age = 0.0, Along = 0.0;                           // seconds since she let it go there; how far along her way
		double Middle[2] = {}, Half[2] = {}, Thick[2] = {}, Thin[2] = {}; // metres to starboard; half a band's breadth; 0 to 1
		/** Its edges (metres to starboard); both 0 where no oil lies. */
		double From() const;
		double To() const;
		/** How thick oil lies Off metres to starboard, and how much of the thin sheen round it. */
		void At(double Off, double& OutThick, double& OutThin) const;
	};
	/** A pool or a slick: an oval, A along (WayX, WayY) and B across. */
	struct Oval
	{
		double X = 0.0, Y = 0.0, WayX = 1.0, WayY = 0.0, A = 1.0, B = 1.0;
		double Thick = 0.0, Thin = 0.0, Age = 0.0;
		int Seed = 0;
	};
	/** What Her holes (Leaks, any ship's; hers are picked out by her key) have let go along the way she has come, the newest
	 * first, and the pools where she lay still. Her: one of a scene's ships, or a piece of a wake broken off. */
	void TrailOf(const FleetWake::Ship& Her, const std::vector<SeaShow::OilLeak>& Leaks, const Wind& Blow, double Now, std::vector<Row>& Rows, std::vector<Oval>& Pools);
	Oval OvalOf(const SeaShow::SlickOut& Slick);

	struct Point
	{
		double X = 0.0, Y = 0.0;
		float Thick = 0.0f, Thin = 0.0f, Old = 0.0f; // 0 to 1: thick black oil, the thin sheen round it, how long it has lain
	};
	struct Sheet
	{
		std::vector<Point> Points;
		std::vector<int32_t> Index; // three to a triangle; seen from above every one turns the same way
		void Clear()
		{
			Points.clear();
			Index.clear();
		}
	};
	/** Every ship's trail at one moment, reckoned once: for the sheet, and for what floats on the oil (a wake's foam is thin and
	 * brown in it). */
	class Trails
	{
	public:
		/** What some rows reach over (none: Left beyond Right). */
		struct Box
		{
			double Left = 1.0e12, Right = -1.0e12, Low = 1.0e12, High = -1.0e12;
			void Take(double X, double Y, double Reach);
			bool Holds(double X, double Y) const { return X >= Left && X <= Right && Y >= Low && Y <= High; }
		};
		/** One ship's trail and pools; and what its rows reach over by eights, since she may cross her own. */
		struct Line
		{
			std::vector<Row> Rows;
			std::vector<Oval> Pools;
			std::vector<Box> Eights;
			Box All;
		};
		static constexpr size_t Eight = 8;

		void Take(const FleetWake::Scene& Of, const std::vector<SeaShow::OilLeak>& Leaks, const Wind& Blow);
		const std::vector<Line>& Lines() const { return Held; }
		bool Any() const { return !Held.empty(); }
		/** How thick a trail's oil lies at a place (0 to 1; the pools and the slicks not asked). */
		double ThickAt(double X, double Y) const;

	private:
		std::vector<Line> Held;
	};
	/** How high the sheet lies over the still sea (metres): under the foam, over the water. */
	constexpr double Level = 0.12;
	/** Lays all the oil there is, coarser the farther it lies from the eye. */
	void Lay(const Trails& Of, const std::vector<SeaShow::SlickOut>& Slicks, double EyeX, double EyeY, Sheet& Out);
}
