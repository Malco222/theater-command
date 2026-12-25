#pragma once

// The battle's replay map (release 2; Brian's yes, 28 November 2026 00:09Z): after a land battle, the after card offers
// REPLAY MAP, and the whole battle plays again in 20 real seconds on a map seen from straight above, north up: the
// woods, the town, the water and the fieldworks as a staff map draws them, every unit as a bar of its side's ink, and
// behind each one that moved the way it went, a plain line that ends under its bar (no head on it: the bar is where it
// went). At the end it holds: the battle's story as the ways they took.
//
// Like the sports pages' diagram of the winning play: the same field, the same players, drawn from above so you see in
// a glance what you could not see from the touchline.
//
// Plain C++, no engine: it reads the battle's own recording (LandFeed::Recording, the views the rules sent, one a
// second of battle), so every block's place on the map is where the rules had it. The scene keeps the map and the
// player (LandBattleReplay.cpp), the screen draws them (LandBattleScreen.cpp, PaintReplay). Behind the ship list's row
// replaymap (-TheaterReplayMap), off until the Mac and the UI director pass it.

#include "Battle/LandFeed.h"

#include <string>
#include <utility>
#include <vector>

namespace LandReplay
{
	/** A patch of ground the map shades: woods, buildings, wet ground (water and marsh), and the fieldworks the rules dig
	 * under a dug-in block (works, bunker: DUG IN). */
	enum class Look
	{
		Woods,
		Town,
		Wet,
		Works
	};
	constexpr int Looks = 4;

	/** A rectangle of one look, in field metres (x east, y north, from the south-west corner): a band of a shape as the
	 * screen fills it (Bands). */
	struct Patch
	{
		double X0 = 0.0, Y0 = 0.0, X1 = 0.0, Y1 = 0.0;
		Look Kind = Look::Woods;
		/** Which of the map's shapes it fills (BandsOf; -1 where it was laid from a shape alone). */
		int Of = -1;
	};

	/** A piece of ground of one look as the map draws it: its outer edge first, then each clearing inside it, every ring
	 * a closed path in field metres (its last point not the first again), filled even-odd. Traced round the field's
	 * cells of that look (cells that touch only at a corner joined), each ring straightened (Straight), then its corners
	 * cut (Cuts): a wood's edge runs as the wood does, not in the cells' steps. Fieldworks are dug square (the rules'
	 * digWorks: a block's box grown to whole cells), so theirs keep the cells' own edges and corners. A shape may reach a
	 * cell past the field's edge, where a wood runs off it: the screen draws only what lies inside. */
	struct Shape
	{
		Look Kind = Look::Woods;
		std::vector<std::vector<std::pair<double, double>>> Rings;
		/**
		 * Fieldworks only: his side has found them, and from which battle time; the map draws them as an outline till
		 * then and filled from then on (Filled). The UI director's rule (mark B, 28 November 2026): "an outline in their
		 * own shape until the unit in them, or the ground they stand on, is found, and filled from then on".
		 *
		 * The rules' own fog hides units and never ground: the field is sent whole before the first shot, and "fieldworks
		 * are known where they are built" (sim.ts), so where a work lies is no secret and its outline stands from the
		 * first frame. What it waits for is who is in it. The recording has no "found" for ground, so it is read from the
		 * blocks: the first view in which one his side can see has some of its ground in the work, an enemy in it once
		 * found or a block of his own come into it. Works on his own side's ground (its deployment zone) are his own, and
		 * a film hides nothing: both filled from the first view.
		 */
		bool bFound = false;
		double FoundAt = 0.0;
	};

	/** A line the map draws under the blocks, from the ground the scene laid (LandField's): a hedgerow (a lane's bank
	 * and a garden hedge with them), a stone wall, a lane. */
	enum class Edge
	{
		Hedge,
		Wall,
		Lane
	};

	/** A building the scene laid (LandField::HouseFoot): its middle, the heading of its long side (radians from east),
	 * its length and depth, metres. */
	struct Building
	{
		double X = 0.0, Y = 0.0, Yaw = 0.0, Long = 0.0, Deep = 0.0;
	};

	struct Line
	{
		Edge Kind = Edge::Hedge;
		/** Field metres, inside the field, a point at least LineStep from the one before (the last kept as it was). */
		std::vector<std::pair<double, double>> Points;
	};

	/** How a block's part in the battle ended, as its recording tells it (none: still in it). */
	enum class End
	{
		None,
		/** Its men all gone where it stood (its strength 0 in a view his side could read): the map holds it there. */
		Destroyed,
		/** It broke and ran off the field (the rules' "gone", sim.ts's "has fled the field"; its men went with it). */
		Fled,
		/** It fell back out of the fight in order (the rules' "withdrawn": at its out line, or off its own edge). */
		FellBack,
		/** It is in no later view, and the recording does not say why. */
		Gone
	};

	/** One block at one view of the battle. */
	struct Mark
	{
		double T = 0.0, X = 0.0, Y = 0.0, Face = 0.0;
		std::string State;
		/** His side knew it then (his own; an enemy his side had met: live.ts landUnitOut's known; a film knows all). In
		 * the view the rules take as the battle ends (it knows every block), what his side knew the view before. */
		bool bSeen = true;
	};

	/** A point of a block's way, kept where it had gone far enough from the last. */
	struct Step
	{
		double T = 0.0, X = 0.0, Y = 0.0;
	};

	/** One block over the whole battle. */
	struct Piece
	{
		int Id = 0, Side = -1;
		/** Its nation's code, from its block (empty where the recording does not say). */
		std::string Nat;
		/** Its kind (inf, arm, art, ...; empty where his side never met it) and its ground: frontage and depth, metres. */
		std::string Kind;
		double W = 150.0, D = 40.0;
		std::vector<Mark> Marks;
		/** Its way, thinned: the first mark, every mark at least WayStep metres from the last kept, the last mark. */
		std::vector<Step> Way;
		/** Destroyed (its marks end at the view that says so) or gone from the views, and from when; the rest of its ends
		 * are read from its marks' states (PoseAt). */
		End Ended = End::None;
		double EndedAt = 0.0;
	};

	/** The map: the field, the ground's patches, the town, every block, the battle's span. */
	struct Map
	{
		double W = 0.0, H = 0.0;
		/** The battle time of the first view and of the last: the replay's span. */
		double T0 = 0.0, T1 = 0.0;
		/** The side he commanded (0 the attacker, 1 the defender), -1 a film. */
		int Me = -1;
		std::string Title, TownName;
		double TownX = 0.0, TownY = 0.0, TownR = 0.0;
		/** The nations of the bars drawn in brass (0) and in slate (1), as the key names them ("American", "British"): brass
		 * is his side's (a film's attacker's), slate the other's; the side's lead nation first, then each other nation in
		 * the order its blocks came. An enemy nation none of whose blocks his side found before the battle's end is left
		 * out, for the fog hid it; where that leaves none, the other side's lead nation, whom he knew he was fighting. */
		std::vector<std::string> Nations[2];
		/** The woods, the built ground and the wet ground, each piece a shape. */
		std::vector<Shape> Shapes;
		/** The shapes as bands for the screen (BandsOf): laid once for the step it asks, again only if it asks another. */
		mutable std::vector<Patch> Banded;
		mutable double BandedStep = 0.0;
		/** The hedgerows, walls and lanes (none until the scene adds its ground's: AddLine). */
		std::vector<Line> Lines;
		/** The buildings, as small blocks (none until the scene adds its ground's: AddBuilding). */
		std::vector<Building> Buildings;
		/** Some fieldworks lie on the field: the key's DUG IN (all through the 20 seconds, found yet or not). */
		bool bWorks = false;
		std::vector<Piece> Pieces;
		/** Some block stands on the map at some view before his side has found it (drawn as its outline then): the key's
		 * NOT YET FOUND is shown only for such a map, all through its 20 seconds. Never on a film's. */
		bool bUnfound = false;
		/** Some block was destroyed, fled, fell back or is gone by the last view: the key's DESTROYED, FLED, FELL BACK and
		 * GONE, each shown only where the map has one. */
		bool bDestroyed = false, bFled = false, bFellBack = false, bGone = false;
		/** A live map's last second of play (the last view before the battle's end): its time, and of the enemy's blocks
		 * then, how many his side had found (Found -1: a film's, or no such view). */
		double PlayEnd = 0.0;
		int Found = -1, Enemies = 0;
	};

	/** A traced edge is straightened first: it keeps only the points that stand further than this share of a cell from
	 * the straight stretch the kept points make (Douglas and Peucker's way), so a cell's step is never drawn. */
	constexpr double Straight = 0.3;
	/** Then its corners are cut this many times (Chaikin's way: each stretch's quarter and three quarters kept). */
	constexpr int Cuts = 2;
	/** A line's points are kept this far apart at least (metres): a few pixels on the map (a 3 km field across a
	 * thousand), so Normandy's fifteen hundred hedgerows stay a few thousand points to draw. */
	constexpr double LineStep = 10.0;
	/** A wall's points this far apart at least, and its corners (a turn of more than 30 degrees) kept wherever they fall:
	 * a farmyard's wall is 12 to 16 m a side, so its corners stay square. */
	constexpr double WallStep = 3.0;
	/** A block's way keeps a point once it is this far from the last kept (metres). */
	constexpr double WayStep = 20.0;
	/** A block whose way is shorter than this has not moved: no arrow (metres). */
	constexpr double LeastMove = 60.0;

	/** The ground word's look ("woods", "park": woods; "buildings", "suburb", "industry": town; "water", "marsh": wet;
	 * "works", "bunker": works), false for the rest (open, field, road, rough, ...). */
	bool LookOf(const std::string& Ground, Look& Out);

	/** Whether a shape is filled at a battle time: every wood, town and water always; fieldworks once found (Shape). */
	bool Filled(const Shape& S, double T);

	/** The key's words for one ink's nations: "American", "American and British", "American, British and Canadian". */
	std::string Listed(const std::vector<std::string>& Names);

	/** The map from the battle's recording; false (and why) where it has no field or no views to replay. */
	bool Build(const LandFeed::Recording& Rec, Map& Out, std::string& OutWhy);

	/** A map laid before (Build) brought up to its recording's last view while the battle is still fought (LandMoments' skip,
	 * release 2): its units, their ways and ends, the works found and the nations, all afresh. Its ground stays. */
	void Refresh(const LandFeed::Recording& Rec, Map& M);

	/** Where a block stands at a battle time, as the map draws it. */
	struct Pose
	{
		/** On the field yet (before its first view: not). */
		bool bThere = false;
		double X = 0.0, Y = 0.0, Face = 0.0;
		bool bSeen = true;
		/** Its state's word then. "gone": it broke and ran off the field (the rules' only gone, sim.ts's "has fled the
		 * field": its men went with it, never destroyed). "withdrawn": it fell back out of the fight (R, ALL FALL BACK, or
		 * the rules' own pulling back of a worn block or a sniper team), stopped at its out line. "routing": running. */
		bool bGone = false, bOff = false, bRouting = false;
		/** How its part had ended by then (End::None: still in the fight, routing or not). */
		End Ended = End::None;
	};

	/** Where a shape crosses the level line at Y (field metres): its runs inside, west to east, even-odd. */
	std::vector<std::pair<double, double>> Across(const Shape& S, double Y);

	/** A shape as level bands Step metres deep, inside the field (W by H), for the screen to fill: each band's runs at its
	 * middle, a band carried up the next while every run holds within a quarter of the step. */
	std::vector<Patch> Bands(const Shape& S, double Step, double W, double H);

	/** Every shape of the map as bands (Bands), in the map's order of shapes, kept on the map for that step. */
	const std::vector<Patch>& BandsOf(const Map& M, double Step);

	/** A path (closed: bClosed, its first point again at its end) cut to the field (W by H): each piece inside a path of
	 * its own; none where nothing lies inside. */
	std::vector<std::vector<std::pair<double, double>>> Clip(const std::vector<std::pair<double, double>>& Points, bool bClosed, double W, double H);

	/** A line of the ground added to the map: cut where it leaves the field (each piece inside a line of its own),
	 * thinned to LineStep (a wall to WallStep, its corners kept); nothing where no piece of it lies inside. */
	void AddLine(Map& M, const std::vector<std::pair<double, double>>& Points, Edge Kind);

	/** A building added to the map, where its middle lies on the field (nothing where it has no size). */
	void AddBuilding(Map& M, double X, double Y, double Yaw, double Long, double Deep);

	/** The block's pose at a battle time: between its two views, the place and facing in proportion; the state and what
	 * his side knew from the earlier. */
	Pose PoseAt(const Piece& P, double T);

	/** The block's way up to a battle time: its kept points before it, and its place then last. */
	std::vector<std::pair<double, double>> WayTo(const Piece& P, double T);

	/** The block's way from one battle time to a later one as far as his side has seen it: from where it was then, or where
	 * it was last found since; none while his side does not know where it is. What a map shown while the battle is fought
	 * may draw. */
	std::vector<std::pair<double, double>> WayKnown(const Piece& P, double From, double T);

	/** A block's pose as the map draws it: one that has run past the field's edge at the place it crossed; one that fled
	 * drawn wholly inside that edge, so that its stroke out across it shows. */
	Pose Drawn(const Map& M, const Piece& P, const Pose& At);

	/** The length of a way (metres). */
	double Length(const std::vector<std::pair<double, double>>& Way);

	/** The four corners of a block's ground at a pose (front left, front right, back right, back left), field metres. */
	std::vector<std::pair<double, double>> Corners(const Piece& P, const Pose& At);

	/** The field laid into a box on the screen, north up, as large as fits, centred. */
	struct Fit
	{
		double Scale = 1.0, X0 = 0.0, Y0 = 0.0, W = 0.0, H = 0.0;
		/** Turned half round, so that a player whose ground is the field's north has it at the foot, as on his small map
		 * (LandFieldMap); off, north is up. */
		bool bTurned = false;
		/** The field (W by H metres) into the box (its left, top, width, height in screen units). */
		void Into(double FieldW, double FieldH, double BoxX, double BoxY, double BoxW, double BoxH);
		/** A field point (metres) on the screen. */
		std::pair<double, double> On(double X, double Y) const;
	};

	/** The 20 real seconds: a second on the battle's first view, then the battle at an even pace to its last view, which
	 * holds when it is done. */
	class Player
	{
	public:
		static constexpr double Length = 20.0;
		/** The first view held this long before the blocks move (real seconds, inside the 20). */
		static constexpr double Lead = 1.0;

		void Open();
		void Again();
		void Close();
		/** A frame's real seconds. */
		void Tick(double Real);

		bool IsOpen() const { return bOpen; }
		bool IsDone() const { return Age >= Length; }
		/** Real seconds since it began (at most Length). */
		double Played() const { return Age; }
		/** The battle time shown now. */
		double BattleAt(const Map& M) const;

	private:
		bool bOpen = false;
		double Age = 0.0;
	};

	/** A battle time as the map's clock shows it: minutes and seconds ("4:05"). */
	std::string Clock(double Seconds);
}
