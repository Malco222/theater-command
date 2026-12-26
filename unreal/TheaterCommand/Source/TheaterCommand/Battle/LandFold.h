#pragma once

#include <map>
#include <string>
#include <unordered_map>
#include <vector>

/**
 * One name for a corps whose divisions' names would crowd the general's screen (release 2, the land rule row
 * `corpsnames`; Brian, 24 December 2026, "making sure the gameplay during the battles is easy and fun").
 *
 * A campaign battle of a great power is a battle of corps: at Voronezh, May 1942, sixteen German corps attack with 46
 * divisions and 22 support battalions against 28 Soviet units. Every unit has its name over the field, and every unit
 * beyond the edge of his view has its name pinned at that edge; "tagroom" (LandTags) finds each a free place, and some
 * 96 plates stand as a wall round and over the battlefield he came to see. A general reads such a field by corps.
 *
 * Here the units of one corps that lie beyond the same edge of his view, the same way along it, stand under one plate
 * with the corps' name and their number, and so do those on the field whose names would touch (far off, where the ground closes up). They take
 * their own names again as he turns the view to them or comes close enough for them to stand apart.
 *
 * Like a wall map with pins: from across the room one flag for the corps, at the table a pin for each division.
 *
 * A side with few units keeps every name, so a small battle looks as it did. A unit that has something to say keeps
 * its own name (the screen says which: Unit::bOwn), and so does one he holds without the rest under its plate.
 *
 * Plain C++ (no engine): Tools/land_tags/fold.sh.
 */
namespace LandFold
{
	struct Box
	{
		double L = 0.0, T = 0.0, R = 0.0, B = 0.0;
	};

	struct Unit
	{
		int Block = -1;
		bool bMine = true;
		/** The formation it belongs to (empty: none, its own name always). */
		std::string Parent;
		/** A gun team of its corps (machine guns, mortars), not a division. */
		bool bTeam = false;
		/** It keeps its own name whatever its corps does. */
		bool bOwn = false;
		/** He holds it. */
		bool bChosen = false;
		/** Its name as it would stand by itself: the upper left corner, which may be off the field, and the size. */
		double X = 0.0, Y = 0.0, W = 0.0, H = 0.0;
		/** Its army has broken and it runs: no news of this one unit any more, so it goes under a plate with those of its
		 * corps that run too, and never with those that don't (23 plates with FLEEING lay over the field in the chase at
		 * Voronezh; the land testers, SCREENS7-5). */
		bool bRuns = false;
	};

	enum class Where { Field, Left, Right, Top, Bottom };

	struct Corps
	{
		/** A number of its own for the places' book (LandTags), the same from one time to the next: -2 and below. */
		int Id = -2;
		std::string Parent;
		bool bMine = true;
		/** Gun teams only. */
		bool bTeams = false;
		/** Those that run from a battle their army has lost. */
		bool bRuns = false;
		/** He holds them all. */
		bool bChosen = false;
		/** On the field shown, or beyond which edge of it. */
		Where At = Where::Field;
		/** The units under its name, in the order they were given. */
		std::vector<int> Blocks;
		/** The middle of their names: where its own wants to stand. */
		double X = 0.0, Y = 0.0;
	};

	struct How
	{
		/** A side with fewer units than this on the field keeps every name. */
		int BigFrom = 13;
		/** Two names of one corps on the field nearer than this, each way, go under one; under one already, they part
		 * only once they are further apart than Apart (so that a name does not flicker as the view moves). */
		double Near = 6.0, Apart = 22.0;
		/** A unit under an edge's plate comes back onto the field once its name is this far inside the edge. */
		double Inside = 24.0;
		/** Units of one corps beyond two edges that meet go under one plate where their names, pinned at those edges, would
		 * stand nearer each other than this (round the corner from each other). */
		double Corner = 150.0;
		/** Units of one corps beyond the same edge go under one plate only where their names, pinned at that edge, would
		 * stand nearer than this from one another along it, or from one that does (a corps beyond both ends of an edge,
		 * the enemy's tanks on either flank, is two plates, one each way); under one already, they part only once they
		 * are further apart than AlongApart. */
		double Along = 450.0, AlongApart = 540.0;
	};

	/** A formation's name as short as a plate wants it: without what it is made of in brackets after it, and without the
	 * army before a colon ("Seventh Army: LXXXIV Corps (352nd and 716th Divisions)" is "LXXXIV Corps"). */
	std::string Brief(const std::string& Parent);

	class Book
	{
	public:
		/** The corps that stand under one name now, his own first, each side's in the order of their first unit. Field:
		 * the part of the screen the names may stand in. */
		const std::vector<Corps>& Fold(const std::vector<Unit>& Units, const Box& Field, const How& By = How());
		/** The corps of the last Fold that a unit stands under, an index into its answer; -1: under its own name. */
		int CorpsOf(int Block) const;
		const std::vector<Corps>& Last() const { return Folded; }
		void Reset();

	private:
		int IdOf(const std::string& Key);

		std::vector<Corps> Folded;
		std::unordered_map<int, int> Of;
		/** Where the units under a corps' name stood last time. */
		std::unordered_map<int, Where> Was;
		/** The number of the plate each stood under last time. */
		std::unordered_map<int, int> Under;
		std::map<std::string, int> Ids;
	};
}
