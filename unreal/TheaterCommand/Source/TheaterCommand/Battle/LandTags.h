#pragma once

#include <cstddef>
#include <unordered_map>
#include <utility>
#include <vector>

/**
 * Room for every unit's name on the general's screen (release 2, the trial word "tagroom"; Brian's own Mac pictures of
 * 22 December: name plates printed over each other, and under the messages at the top left).
 *
 * A name stands over its unit. Two units close together on the screen, or a dozen beyond its upper edge, all want the
 * same place, and each was drawn there. Here each takes the free place nearest its own, one after another as people
 * find seats in a row: the units on the screen before those beyond its edge, his own before the enemy's, then always in
 * the same order, so that nobody's place depends on who moved last. A name keeps the side it went to unless another is
 * a good deal nearer, and slides to a new place rather than jumping, so the names do not dance as the view moves; but
 * where the slide would take it across another name it goes there at once, for two over each other can't be read.
 *
 * Plain C++ (no engine): Tools/land_tags/run.sh lays out crowded screens and flies a view over an army with it, and
 * holds every place against the plain way of finding it (land_tags_plain.h), which weighed every place there is: in a
 * battle of a hundred names that cost more than painting the rest of the screen many times over, every frame.
 */
namespace LandTags
{
	struct Box
	{
		double L = 0.0, T = 0.0, R = 0.0, B = 0.0;
	};

	/** One name as it would stand by itself: over its unit, its upper left corner here, which may be off the screen. */
	struct Want
	{
		int Block = -1;
		double X = 0.0, Y = 0.0, W = 0.0, H = 0.0;
		bool bMine = true;
	};

	struct Place
	{
		double X = 0.0, Y = 0.0;
		/** Its unit's place is off the field shown: it stands at the edge nearest it. */
		bool bEdge = false;
		/** It stands aside from where it would by itself. */
		bool bAside = false;
	};

	/** The clear strip between two names, or a name and a message. */
	constexpr double Gap = 4.0;

	class Layout
	{
	public:
		/** A place for each of Wants, in their order, inside Field and off everything in Taken. Dt: the seconds since the
		 * last time. */
		const std::vector<Place>& Lay(const std::vector<Want>& Wants, const std::vector<Box>& Taken, const Box& Field, double Dt);
		/** The places as last laid. */
		const std::vector<Place>& Last() const { return Places; }
		void Reset();

	private:
		/** Where a unit's name stood last, from its own place: where it was going, and how far short of that it was. */
		struct Stand
		{
			double X = 0.0, Y = 0.0, LagX = 0.0, LagY = 0.0;
			unsigned Seen = 0;
		};
		std::unordered_map<int, Stand> Stands;
		unsigned Round = 0;
		std::vector<Place> Places;
		std::vector<Box> Full;
		std::vector<size_t> Order;
		/** A place to try along one way of the screen, beside or under something in the way: the least a name there can
		 * cost, where it is, and which it was of those offered. */
		struct Edge
		{
			double Least = 0.0, At = 0.0;
			size_t Nth = 0;
			bool operator<(const Edge& Other) const { return Least != Other.Least ? Least < Other.Least : At != Other.At ? At < Other.At : Nth < Other.Nth; }
		};
		std::vector<Edge> Cols, Rows;
		/** In one row of places: the stretches shut by what lies level with it, and the openings between them. */
		std::vector<std::pair<double, double>> Shut, Open;
		/** What lies in each level strip of the screen, as numbers into Full. */
		std::vector<std::vector<size_t>> Strips;
	};
}
