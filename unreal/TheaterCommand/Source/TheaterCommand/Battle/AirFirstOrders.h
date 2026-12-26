#pragma once
// Orders before the formations meet (release 2, the row flyFirstOrders; Brian, 24 December 2026 12:37Z: "making sure the
// gameplay during the battles is easy and fun"). The opening film runs straight into the fight, so an air battle he
// commands gave him no moment to command before its first shot. That moment is when height is decided: fighters above the
// enemy dive first and hit harder, fighters caught climbing hit less hard (src/battle/air/book.ts edge), and a climb takes
// a minute of the battle's clock. Here he gives that one word in the opening film, which runs on, and his staff carries it
// out as each squadron flies, in the stretch no one sees. Nothing waits for it (Brian, 25 December 2026 03:47Z, of the
// wait before a battle: "it is just a waste of time"; a first form of this row held the sky for up to 20 seconds). Nothing
// the rules count is changed: the same orders, given sooner. No engine code: Tools/air_screen/first_orders.sh builds and
// tries it anywhere.

#include "Battle/AirShow.h"

#include <map>
#include <set>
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

	/** A climb worth the order: in time, or a risk that may be taken. */
	inline bool Offers(Climb Now) { return Now == Climb::Ready || Now == Climb::Close; }

	/** What HIGH's button says of a climb now; empty where its own sentence stands (None, Up, Level). */
	std::string HighSays(Climb Now);

	/** Whether the film asks him: one of his fighter squadrons flies and could still get above them, or stands on the ground
	 * and has yet to go up. */
	bool Asks(const std::map<int, AirShow::Group>& Groups, int Side, double TargetX, double TargetY, double Scale);

	/** The word he gives in the opening film: his fighters climb above the enemy first. It is the best order an air battle
	 * has (a defender's raids won 55 of 72 with it, 36 without; once the fight is on it only harms; the air tester, 26
	 * December 2026), and who skips the film never saw its button. So once given it stands for the battles after it: the film
	 * says so, he can take it back while the film runs, and it is carried out as the film ends. */
	class FirstWord
	{
	public:
		void Give() { bGiven = true; bWaits = bUsual = false; }
		/** Given as he gave it last time: carried out once the film is over (Go), unless he takes it back before. */
		void AsLastTime() { bGiven = bWaits = bUsual = true; }
		void TakeBack() { bGiven = bGiven && !bWaits; bWaits = bUsual = false; }
		void Go() { bWaits = false; }
		bool Given() const { return bGiven; }
		/** It stands from last time and is not on its way yet. */
		bool Waits() const { return bWaits; }
		/** It was given by last time's word, not by a press today. */
		bool Usual() const { return bUsual; }
		/** The squadrons to send up now, each named once: as soon as it flies and while its climb is in time. None before he
		 * has given his word, and none once the formations have met. */
		std::vector<int> Next(const std::map<int, AirShow::Group>& Groups, int Side, double TargetX, double TargetY, double Scale, bool bMet);
		/** The formations have met with his word given: nothing more is asked of it. */
		bool Over() const { return bOver; }
		/** How many squadrons were sent up, and how many of them have been up there. */
		int Sent() const { return static_cast<int>(Went.size()); }
		int There() const { return static_cast<int>(Reached.size()); }

	private:
		bool bGiven = false, bOver = false, bWaits = false, bUsual = false;
		std::set<int> Went, Reached;
	};

	/** The film's button and the sentence under it: before he has given his word, after, and where last time's stands. */
	std::string FilmAsks(const FirstWord& Word);
	std::string FilmSays(const FirstWord& Word);

	/** What came of it, told as the formations meet. */
	std::string MetSays(int Sent, int There);
}
