#pragma once

#include <cstdint>
#include <utility>
#include <vector>

/**
 * The land round a harbour as sheets that end at its shore, in plain C++ (AIR-SCENE.md item 216). The painted country
 * (Battle/AirLand) is laid as pictures on flat sheets, its sea painted with it. Under a strike on a harbour the water is
 * AAirStage's own, moving and with ships on it, so the sheets are cut along the coast: a sheet's triangles are the land
 * inside its picture, less where a finer picture lies, and between the land's edge and the water stands a shore, a quay's
 * wall or a sloping beach.
 *
 * Places are board metres (x east, y north). The land is the board's rings (place.ground.land), in or out as
 * AirGround::BoardLand has it: land inside any ring, a ring within another land too.
 */
namespace AirShore
{
	using Pt = std::pair<double, double>;

	struct Box
	{
		double X0 = 0.0, Y0 = 0.0, X1 = 0.0, Y1 = 0.0;
	};

	/** Flat triangles over the board, anticlockwise seen from above. */
	struct Sheet
	{
		std::vector<Pt> At;
		std::vector<int32_t> Tris;
	};

	/** The strip from the land's edge down into the water: two points a row, the upper on the edge at the land's height,
	 * the lower Out metres off it. Row K to K + 1 is a face where bJoined[K]. */
	struct Edge
	{
		std::vector<Pt> Top, Foot;
		/** Away from the land, level, a unit vector. */
		std::vector<Pt> Away;
		std::vector<uint8_t> bJoined, bQuay;
	};

	class Land
	{
	public:
		explicit Land(const std::vector<std::vector<Pt>>& Rings);
		bool IsEmpty() const { return Edges.empty(); }

		/** The land inside Whole and, where Hole is given, outside it, in squares of about Cell metres (whole numbers of them
		 * across Whole; Hole's sides on their sides). */
		Sheet Lay(const Box& Whole, const Box* Hole, double Cell) const;

		/** The land's edge within Reach metres of (X, Y), Beach metres broad; along Quay's line (within Near metres of it) a
		 * wall, straight down. A quay of two equal points: none. */
		Edge Shore(double X, double Y, double Reach, double Beach, const Pt Quay[2], double Near) const;

		/** The land as squares of Cell metres from (X0, Y0), row by row from the south: 1 where a square's middle is land. */
		std::vector<uint8_t> Squares(double X0, double Y0, double Cell, int Cols, int Rows) const;

	private:
		struct Side
		{
			double X0 = 0.0, Y0 = 0.0, X1 = 0.0, Y1 = 0.0;
			int32_t Ring = 0;
		};
		/** The stretches of land along the level line at Y, from the west, no two touching. */
		struct Run
		{
			double From = 0.0, To = 0.0;
			int32_t Left = -1, Right = -1; // the sides they begin and end at
		};
		void Runs(const std::vector<int32_t>& Among, double Y, std::vector<Run>& Out) const;
		std::vector<Side> Edges;
		std::vector<std::vector<Pt>> Kept;
	};

	/** Something standing or lying on a quay: a box, its middle, its length along Heading (compass degrees), from Low to
	 * Top metres over the sea, its paint 0xRRGGBB. */
	struct Load
	{
		double X = 0.0, Y = 0.0, Long = 0.0, Wide = 0.0, Low = 0.0, Top = 0.0, Heading = 0.0;
		uint32_t Paint = 0;
	};

	/** What a working quay is covered with: the cranes' rails and the railway's tracks, strings of wagons, and goods in
	 * stacks. From the harbour's yard as src/battle/air/harbours.ts lays it (x, y, ground, length, width, height, heading,
	 * kind): on every apron (the water to the left of its heading) and every pier, clear of sheds and cranes. The same yard
	 * gives the same quay. */
	std::vector<Load> OnTheQuay(const std::vector<std::vector<double>>& Yard);

	/** One flat stone face of a breakwater: three corners, x and y on the board, z metres over the sea, its paint 0xRRGGBB. */
	struct Stone
	{
		double At[3][3] = {};
		uint32_t Paint = 0;
	};

	/** A breakwater of tipped rock, from its row of the harbour's yard (x, y, ground, length, width, height, heading, kind):
	 * the roadway along its top in cast lengths, and the rock down both sides and round both ends into the water, no two
	 * stones alike, dark and green where the sea wets them. The same row gives the same stones. Nothing for any other row. */
	std::vector<Stone> Tipped(const std::vector<double>& Row);

	/** How high what stands in a harbour goes, metres over the sea: its breakwaters and piers, sheds, cranes with their jibs
	 * whichever way they are turned, harbour lights and oil tanks. For what flies low over it. */
	class Standing
	{
	public:
		Standing(const std::vector<std::vector<double>>& Yard, const std::vector<std::vector<double>>& Tanks);
		/** 0 where nothing stands. */
		double At(double X, double Y) const;

	private:
		struct Block
		{
			double X = 0.0, Y = 0.0, AlongX = 0.0, AlongY = 0.0, HalfLong = 0.0, HalfWide = 0.0, Reach = 0.0, Top = 0.0;
		};
		std::vector<Block> Blocks;
	};
}
