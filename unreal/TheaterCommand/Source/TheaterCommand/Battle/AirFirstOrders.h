#pragma once
// Orders before the formations meet (release 2, the row flyFirstOrders; Brian, 24 December 2026 12:37Z: "making sure the
// gameplay during the battles is easy and fun"). The clock ran fast from the last frame of the opening film until the
// formations met, behind a black since flyTimeCut, so an air battle he commands gave him no moment to command before its
// first shot. That moment is when height is decided: fighters above the enemy dive first and hit harder, fighters caught
// climbing hit less hard (src/battle/air/book.ts edge), and a climb takes a minute of the
// battle's clock. Here the sky runs on at his own pace, once, until he flies on or a short wait is over, and the screen
// says whether a climb would still be in time. Nothing the rules count is changed: the same orders, given sooner. No
// engine code: Tools/air_screen/first_orders.sh builds and tries it anywhere.

#include "Battle/AirShow.h"

#include <map>
#include <string>
#include <vector>

namespace AirFirstOrders
{
	/** The rules' heights (src/battle/air/book.ts SKY.bands): the highest, where a formation counts as up there, and the
	 * air seconds and metres of a climb from one to the next. */
	constexpr double HighM = 7200.0, UpThereM = 5850.0, StepM = 2700.0, StepAirS = 120.0;

	/** What a climb to the highest height would do now for the fighters asked about. */
	enum class Climb
	{
		None,     // none of them can take it: no fighters, on the ground, going home, down on the column
		Up,       // they are up there, or on their way
		Level,    // an enemy formation in sight is up there already: a climb brings them level with it, not above it
		Ready,    // up before the soonest they could meet anybody
		Close,    // perhaps, perhaps not
		Late,     // as everybody flies now they meet the enemy on the way up
		Fighting  // they are in a fight
	};

	struct Weighed
	{
		Climb Now = Climb::None;
		/** The fighters that would take the order. */
		std::vector<int> Who;
	};

	/**
	 * Side is his (0 the raider, 1 the defender); Asked the squadrons asked about, all of his where empty; Target the
	 * raid's; Scale the air seconds a battle second. Groups is what his side sees, so nothing here tells him more.
	 */
	Weighed Weigh(const std::map<int, AirShow::Group>& Groups, int Side, const std::vector<int>& Asked, double TargetX, double TargetY, double Scale);

	/** True once one of his fighter squadrons is in the air and can take an order. */
	bool AnyUp(const std::map<int, AirShow::Group>& Groups, int Side);

	/** Whether the strip offers the climb: where it is in time, and where it is a risk he may take. */
	inline bool Offers(Climb Now) { return Now == Climb::Ready || Now == Climb::Close; }

	/** What HIGH's button says of a climb now; empty where its own sentence stands (None, Up, Level). */
	std::string HighSays(Climb Now);

	/** The sentence on the strip while the sky waits. */
	std::string StripSays(Climb Now, bool bClimbing);

	/** The wait itself: once a battle, from when his fighters are up and the picture is clear until the formations meet, he
	 * flies on, or the time is out. */
	class Moment
	{
	public:
		/** Real seconds it waits; at least so many left after an order; and so many after the climb, to see them go. */
		double LongS = 20.0, AfterOrderS = 12.0, AfterClimbS = 4.0;

		struct Told
		{
			double Real = 0.0;
			bool bFilm = false;  // the opening film or the black still covers the picture
			bool bUp = false;    // AnyUp
			bool bMet = false;   // the formations have met, or the battle is over
			bool bHeld = false;  // the clock is stopped, or a question stands
		};
		/** A frame. True while the clock is to run at his own pace. */
		bool Step(const Told& Now);
		/** He gave an order, or took a squadron in hand. */
		void Orders();
		/** He sent them up. */
		void Climbs();
		void FlyOn();

		bool Waits() const { return Is == Stage::Waits; }
		bool Over() const { return Is == Stage::Over; }
		bool Climbing() const { return bClimbs; }
		/** The share of the wait that is left, 1 to 0, and the real seconds it has stood. */
		double Left() const;
		double Stood() const { return StoodS; }

	private:
		enum class Stage { Before, Waits, Over };
		Stage Is = Stage::Before;
		double LeftS = 0.0, StoodS = 0.0;
		bool bClimbs = false;
	};
}
