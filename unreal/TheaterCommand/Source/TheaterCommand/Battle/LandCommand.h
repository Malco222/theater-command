#pragma once

// The general's command of a live ground battle (release 2; Brian, 22 November 2026: "im the general who controls their
// deployment and who to attack and move on a map with tactics"; "i also want the game play to be smooth, fun, and
// realistic"). Plain C++, no engine: the cloud test drives it as the screen does.
//
// What the screen asks and what it says back, kept apart from the drawing: each block's tag (where it stands now, whose
// it is, its order and whether that order is still on the air), which blocks are in his hand, what a click or a drag
// means (go there, attack that, form a line along this), and the order it makes, as the rules take it (TC.landOrder's
// command, JSON). The rules have the last word on every order and placing; this only asks.
//
// Like a coach's clipboard: the players' places as they stand, a ring round the ones he is talking to, and the play he
// calls written in the league's own words. The players run it.

#include "Battle/LandFeed.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace LandCommand
{
	/** What a block's tag says of whose it is: his staff's (the computer runs it), his own (taken in hand), an order of
	 * his on the air to it; the enemy's, met or not yet; gone from the field. */
	enum class Chip : uint8_t
	{
		Staff,
		Yours,
		Radio,
		Enemy,
		Unseen,
		Gone
	};

	/** A block on the general's map now (the view at or before the time shown, eased to the next). */
	struct Tag
	{
		int Block = 0;
		/** 0 the attack, 1 the defence. */
		int Side = -1;
		double X = 0.0, Y = 0.0;
		/** Radians, 0 north, clockwise. */
		double Face = 0.0;
		/** Its frontage and depth, metres. */
		double W = 0.0, D = 0.0;
		/** The header's words: its name, its short name, the formation it belongs to, its kind (inf, arm, art, ...). */
		std::string Name, Short, Parent, Kind;
		/** A support team's kind ('mg', 'mor'; empty for every other block): its card says MACHINE-GUNS or MORTARS. */
		std::string Team;
		double Str = 1.0, Mor = 1.0;
		int Figures = 0, Figures0 = 0;
		/** The real men it stands for now (-1 not said: an enemy not met) and at the start; the men drawn for it on the
		 * field (its men's tracks so far); and its side's drawing ratio, one figure for Ratio men (0 for a block of tanks
		 * or guns, or none drawn yet). The historian, 22 November 05:50Z: the parent line carries the real men and the
		 * ratio, as Brian's 04:14Z rule asks. */
		int Men = -1, Men0 = 0, Drawn = 0, Ratio = 0;
		/** (SCREEN-3, Brian's rule 4) A tank block's real tanks (0 not said, or not a tank block) and the tanks drawn for it
		 * on the field so far: its plate says "about 50 tanks, shown as 5". */
		int Afv = 0, Tanks = 0;
		/** steady, wavering, routing, gone, withdrawn ("unknown" for an enemy not met); what it is doing. */
		std::string State, Act;
		bool bMine = false;
		/** An enemy the player's men have met (else only where it stands and whether it moves). */
		bool bKnown = true;
		/** His, in the fight, not routing and not a fortification: it takes his orders. */
		bool bOrderable = false;
		bool bTaken = false;
		bool bChosen = false;
		/** His own: the number key it is tied to (1 to 9; 0 none), General::Tie. */
		int Group = 0;
		/** Hidden from the other side (in woods, not yet found): his own show the forest mark; the enemy's are not shown. */
		bool bHidden = false;
		/** An enemy found by its fire, not yet located; and his own firing into cover at a point (reconnaissance by fire). */
		bool bVague = false, bSearch = false;
		double SearchX = 0.0, SearchY = 0.0;
		/** Sound ranging (release 2): the circle a battery is known to stand in while its own fire is still locating it,
		 * metres; 0 none. The enemy's (bRanged) stands on his screen by its circle alone: X and Y above are the circle's
		 * middle, never the guns' own place, which is VeilX, VeilY short of it (what the scene moves its sound by; given a
		 * moment before the circle too, for the first round), and a click anywhere in the circle is a click on it. His own
		 * keeps its place: the circle is what the enemy has of it. */
		bool bRanged = false;
		double RingX = 0.0, RingY = 0.0, RingR = 0.0, VeilX = 0.0, VeilY = 0.0;
		/** His own: a tank with hedge cutters (it can punch a gap in a hedge), and the smoke it can still lay (-1 none). */
		bool bCutter = false;
		int Smoke = -1;
		/** His own, holding until relieved: waiting (dug in where it stands while not free), the battle second help can
		 * reach it, help never came (its men break sooner), no longer waiting. */
		bool bWaits = false, bWaitLate = false, bWaitFree = false;
		double WaitDue = -1.0;
		/** Seconds till his order reaches it, -1 none on the air. */
		double OrderIn = -1.0;
		Chip Says = Chip::Staff;
		/** Its order (move, attack, withdraw; empty none), the point it goes to, the block it attacks (-1) and its path. */
		std::string OrderKind;
		double OrderX = 0.0, OrderY = 0.0;
		int OrderTarget = -1;
		std::vector<std::pair<double, double>> Path;
	};

	/**
	 * A corps coming up from next door, not yet on the field (neighbours join the fight, release 2; the campaign card
	 * priced it in): his own side's, and the enemy's his staff knows of. It walks on whole at its time, at a point on the
	 * field's edge, its blocks under his staff like the rest.
	 */
	struct Neighbour
	{
		int Corps = 0;
		/** 0 the attack, 1 the defence; his own side's or the enemy's. */
		int Side = -1;
		bool bMine = false;
		/** The formation's name (its blocks' parent), its leading kind (arm where it brings tanks, else its first block's),
		 * its blocks, and the real men it brings (his own; -1 for the enemy's, not counted by his staff). */
		std::string Name, Kind;
		int Units = 0, Men = -1;
		/** Battle seconds till it walks on (0 at its time), the card's word for when (early, midway, late; may be empty),
		 * and where: the field's edge (south, north, west, east) and the point on it, field metres. */
		double In = 0.0;
		std::string Edge, Arrive;
		double X = 0.0, Y = 0.0;
	};

	/** Where one block of a line would stand (the rules' own lining up, for the line drawn while he drags). */
	struct Ghost
	{
		int Block = 0;
		double X = 0.0, Y = 0.0, Face = 0.0;
	};

	class General
	{
	public:
		/** From the battle's header: his side (none: a film, nothing to command) and each block's words. */
		void Begin(const LandFeed::Recording& Rec);
		/** The tags at battle time T (the screen's): each block from the view at or before T, eased toward the next. */
		void Update(const LandFeed::Recording& Rec, double T);

		const std::vector<Tag>& Tags() const { return Shown; }
		const Tag* TagOf(int Block) const;
		/** The corps still coming up from next door at the screen's time, soonest first (none: empty). */
		const std::vector<Neighbour>& Neighbours() const { return Coming; }
		/** His own corps' despatch riders at the screen's time, each eased toward the next view (none: empty). */
		const std::vector<LandFeed::Rider>& Riders() const { return RidersNow; }
		/** The rider nearest the point within Reach metres, as an index into Riders(); -1 none. */
		int RiderAt(double X, double Y, double Reach) const;
		/** 0 the attack, 1 the defence, -1 a film. */
		int Side() const { return Me; }
		/** The battle time the tags were last read at (the screen's). */
		double Now() const { return ReadAt; }
		/** The setup step is open: he stands his blocks on his ground, the clock still. */
		bool Deploying() const { return bSetup; }

		// ---- Picking (ground points: the screen finds the ground under the pointer; Reach, metres, from its zoom) ----
		/** His orderable block nearest the point within Reach (or over whose ground it falls), -1 none. */
		int MineAt(double X, double Y, double Reach) const;
		/** An enemy block on the field nearest the point within Reach (met or not: he may attack what he sees), -1 none. */
		int EnemyAt(double X, double Y, double Reach) const;

		// ---- His hand: the blocks he has picked up ----
		/** A click on his block: it alone in hand, or (bAdd, Shift) added or put down again. */
		void Pick(int Block, bool bAdd);
		/** A box drawn round several: the orderable among them in hand (bAdd keeps those already in it). */
		void Choose(const std::vector<int>& Blocks, bool bAdd);
		void Clear();
		/** In hand, orderable now, in the order picked up. */
		std::vector<int> Chosen() const;
		/** Tab: his next orderable block after the first in hand (bBack the one before), alone in hand; -1 none. */
		int Next(bool bBack);

		// ---- Orders, as TC.landOrder takes them (JSON; "" when nothing in hand can take it) ----
		/** One click on the field with blocks in hand: an enemy there is attacked (guns alone fire on it and stay where
		 * they are), else they go there, keeping their shape; at the double when bRun. */
		std::string Click(double X, double Y, double Reach, bool bRun) const;
		std::string Move(double X, double Y, bool bRun) const;
		std::string Attack(int Enemy) const;
		std::string FireOn(int Enemy) const;
		/** Reconnaissance by fire: those in hand stand and fire into the cover at a point (a wood, a hedge) to flush out
		 * what hides there (the historian's check, 22 November); "" with none in hand. */
		std::string FireInto(double X, double Y) const;
		/** A line from (X0, Y0) to (X1, Y1): the blocks spread along it, facing the enemy's side. */
		std::string Line(double X0, double Y0, double X1, double Y1) const;
		std::string Hold() const;
		std::string FallBack() const;
		/** Handed back to his staff (those he took in hand). */
		std::string ToStaff() const;
		/** The rules' own lining up of the blocks in hand along a line (for the line drawn while he drags). */
		std::vector<Ghost> LineUp(double X0, double Y0, double X1, double Y1) const;

		// ---- Hedge cutters and smoke on call (Brian, 22 November 14:19Z; shown only where the rules give a block one) ----
		/** The first block in hand with hedge cutters, -1 none. */
		int Cutter() const;
		/** Those in hand with smoke still to lay. */
		std::vector<int> Smokers() const;
		/** The cutter in hand punches a gap in the hedge at (X, Y) (the screen snaps the point to a hedge first). */
		std::string Cut(double X, double Y) const;
		/** Those in hand with smoke lay a line of it from (X0, Y0) to (X1, Y1). */
		std::string SmokeLine(double X0, double Y0, double X1, double Y1) const;

		// ---- Hold until relieved (release 2; Brian, 22 November 12:48Z; the rules decide who may, and say why not) ----
		/** A corps of his is coming up from next door, or is on the field: help that a block of his may wait for. */
		bool HelpComing() const { return bHelp; }
		/** Those in hand on foot, not waiting already (the rules take one a corps and say why for the rest). */
		std::vector<int> Waiters() const;
		/** Those in hand on foot dig in and wait for help. */
		std::string Wait() const;

		/**
		 * An order he has just given, shown at once: the screen runs a couple of battle seconds behind the rules, so the
		 * views only say what they made of it once the screen reaches the moment it was given (Until: the rules' time
		 * then, and a little). Till then its blocks' tags say it is on the air, with its route (Kind: move, attack,
		 * withdraw, hold, line; staff hands them back), each block to its own point (Points, one a block, or one for all).
		 */
		void Sent(const std::vector<int>& Ids, const std::string& Kind, const std::vector<std::pair<double, double>>& Points, int Target, double Until);

		// ---- The setup step ----
		/** Whether the block may stand there as far as the screen can tell (wholly inside his ground; the rules decide
		 * the rest: water, a bend's lanes, another block). */
		bool MayStand(int Block, double X, double Y) const;
		/** His ground [x0, y0, x1, y1]. */
		const double* Room() const { return RoomAt; }

		// ---- Drawing up while he places his army (release 2; Brian, 26 November 2026: "i should be able to move my units
		// in a formation before the battle begins during the deployed phase"). A control of the setup step: the rules'
		// own land:place has the last word on every place (TC.landPlaceMany, all of them or none). ----
		/** Those he carries as one when he drags the block Held: every one in hand where Held is one of several in hand,
		 * else Held alone. Each where it would stand with Held set down at (X, Y): its place from Held and its facing kept. */
		std::vector<Ghost> CarryAll(int Held, double X, double Y) const;
		/** Whether every one of them may stand so, as far as the screen can tell (MayStand; none: false). */
		bool MayStandAll(const std::vector<Ghost>& Places) const;
		/** Those in hand along a line drawn on his ground: across it, facing the enemy's side, in the order they stand
		 * now, from end to end of it, and no nearer one another than they can stand (a line too short for them: about
		 * its middle, as close as they can stand). */
		std::vector<Ghost> DrawnLine(double X0, double Y0, double X1, double Y1) const;
		/** TC.landPlaceMany's list for those places: "[[id,x,y,face],...]" ("" for none). */
		static std::string PlaceMany(const std::vector<Ghost>& Places);
		/** TC.landDrawUp's arguments for a formation's word (line, two, wedge, column): "[\"line\",[ids]]", those in
		 * hand named, or none named (every one of his). */
		std::string DrawUp(const std::string& Kind) const;

		// ---- Groups on the number keys (release 2; Brian, 26 November 2026: "you should be able to group units so you
		// can hit the #1 and the units tied to it are all selected"). One number a unit: the last tie wins. ----
		/** What a tie did: how many units were tied, how many of them left another number, and those numbers (ascending). */
		struct Tied
		{
			int Count = 0, Moved = 0;
			std::vector<int> From;
		};
		/** Ties those in hand to the number (1 to 9), each leaving whatever number it had. None in hand: nothing. */
		Tied Tie(int Num);
		/** The number's units that still take orders, in hand (bAdd: added to those in hand). False, and his hand as it
		 * was, where nothing is tied to it or all of its units are gone. */
		bool Take(int Num, bool bAdd);
		/** What the key 0 took in hand: how many, his guns and support teams among them or not, and how many of those stayed out. */
		struct Whole
		{
			int Count = 0, Left = 0;
			bool bGuns = false;
		};
		/** Every unit of his that takes orders, in hand at one press: first those that fight up front (the guns and support
		 * teams stand where they are of use, and a march order for all would drag them along); where just those are in hand
		 * already, or he has none, the guns and teams as well. */
		Whole TakeAll();
		/** The number a block is tied to, 0 none. */
		int GroupOf(int Block) const;
		/** The middle of the number's units still on the field (for the view to glide to); false where none. */
		bool GroupAt(int Num, double& OutX, double& OutY) const;
		/** The note for a tie, in the UI director's words of 26 November ("Four units tied to 1; one of them leaves 2."),
		 * "" where nothing was tied. */
		static std::string TiedWords(const Tied& What, int Num);

		/**
		 * The blocks the map of the field shows (release 2; the design director, 26 November 2026: the player's sight
		 * only): his own still on the field, and the enemy's that the field itself shows him, met or not. Never one
		 * hidden from him, and none that has gone or withdrawn. In the tags' order.
		 */
		std::vector<const Tag*> OnMap() const;

	private:
		struct Words
		{
			int Id = 0, Side = -1;
			std::string Name, Short, Parent, Kind, Team;
			double W = 0.0, D = 0.0;
			int Figures0 = 0, Men0 = 0, Afv = 0;
			/** Drawn as tanks or guns (a model), not men. */
			bool bVehicles = false;
		};
		struct Pending
		{
			int Block = 0;
			std::string Kind;
			double X = 0.0, Y = 0.0;
			int Target = -1;
			double Until = 0.0;
		};
		std::vector<Words> Blocks;
		/** The men drawn for each block (by Blocks' order), counted from the tracks so far; each side's ratio. */
		std::vector<int> DrawnOf;
		/** (SCREEN-3) The tanks drawn for each block (by Blocks' order), counted with the men. */
		std::vector<int> TanksOf;
		size_t Counted = 0;
		int RatioOf[2] = { 0, 0 };
		/** The men's tracks counted up to the recording's now, and each side's ratio from them. */
		void CountDrawn(const LandFeed::Recording& Rec);
		std::vector<Tag> Shown;
		std::vector<Neighbour> Coming;
		std::vector<LandFeed::Rider> RidersNow;
		bool bHelp = false;
		double ReadAt = 0.0;
		std::vector<Pending> Given;
		std::vector<int> Hand;
		/** Each tied block and its number (Tie). */
		std::vector<std::pair<int, int>> Groups;
		int Me = -1;
		bool bSetup = false;
		double RoomAt[4] = { 0, 0, 0, 0 };

		const Words* WordsOf(int Id) const;
		std::string Units(const std::vector<int>& Ids) const;
	};

	/** A number as the rules' JSON takes it: finite, to the centimetre. */
	std::string Number(double V);

	/** The nearest point to (X, Y) on any of the lines (each a run of corners), within Reach metres: true and the point
	 * where one is (a hedge for the cutters to snap to), false where none comes that close. */
	bool NearestOnLines(const std::vector<const std::vector<std::pair<double, double>>*>& Lines, double X, double Y, double Reach, double& OutX, double& OutY);
}
