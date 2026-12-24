// A last look back at the burning city (release 2, inside the Battle rules card's row "flyCityBurns"; AIR-SCENE.md item
// 145). Once a battle, as the raid leaves its target and the smoke of its fires stands high, the strategy camera is taken
// for a few seconds: ahead of one of the raid's foremost bombers and above her, looking back past her and those about her
// and down at the city. As the bomb run's eye (AirDesk::BombEye) it is only for the strategy camera, and a hand on the
// camera gives it up at once.
// Plain C++, for Unreal and the tests alike.
#pragma once

#include "Battle/AirCityFire.h"
#include "Battle/AirDesk.h"
#include "Battle/AirShow.h"

#include <functional>
#include <vector>

class AirLookBack
{
public:
	/** Real seconds the shot is held while the clock runs. */
	static constexpr double HoldS = 7.0;
	/** Air seconds since the raid's first fire was lit until its smoke stands high enough to be looked back at; and, when the
	 * fight has wound down and the clock would run the raid home, how few will do. */
	static constexpr double SmokeS = 55.0, SmokeLeastS = 25.0;
	/** How far from the fires the bomber must be, across the ground (metres): no nearer, or the city lies under her; no
	 * farther, or it is a smudge. */
	static constexpr double NearM = 2500.0, FarM = 14000.0;
	/** Real seconds since his hand was last on the camera. */
	static constexpr double QuietS = 6.0;
	/** The fewest fires worth it. */
	static constexpr int FiresLeast = 2;
	/** The eye, in the bomber's spans (at least LeastSpan metres): beyond her on the line from the city, and off that line
	 * to one side or the other and up, so that she stands low and beside the middle, the city and its smoke by her. */
	static constexpr double Beyond = 12.0, Aside = 1.05, Above = 0.62, LeastSpan = 20.0;
	/** Which bomber, and which side: of those within Foremost metres of the farthest from the city, the one with the most
	 * others in the picture round her; none that would have another nearer the eye than Clear spans. */
	static constexpr double Foremost = 220.0, Clear = 3.0;
	/** The lens as it opens and as it ends, degrees across: a push in on the city until its fires fill a good third of the
	 * picture (AIR-SCENE.md item 153: at 38 to 32 they were a sixth of it, five kilometres off), she still beside them. */
	static constexpr double LensFrom = 34.0, LensTo = 18.0;

	/** What the scene tells it each frame. */
	struct Told
	{
		double Real = 0.0;      // the real seconds of this frame the clock ran in (0 while it is held)
		double QuietFor = 0.0;  // real seconds since his hand was last on the camera
		bool bFree = true;      // the strategy camera is his, and no other shot has it (the flyover, the bomb run's eye)
		bool bHomeward = false; // the fight has wound down: the clock is about to run the raid home
		/** Whether one point is seen from another: no cloud between them. None: always. */
		std::function<bool(const AirShow::Vec&, const AirShow::Vec&)> Seen;
	};

	/** Each frame once the show has advanced. MySide: his; the raiders' bombers are looked for on his side first. */
	void Watch(const AirShow::Show& Show, int MySide, const AirCityFire::City& City, const Told& Now);
	/** The shot, as the bomb run's eye gives its own (Part::Fall: a camera of its own, no ridden bay). */
	const AirDesk::BombEye::Shot& Now() const { return Out; }
	bool On() const { return Out.What != AirDesk::BombEye::Part::None; }
	/** Shown, or given up: never taken again this battle. */
	bool Over() const { return bOver; }
	void GiveUp();
	/** For the log and the tests: the air seconds it began and ended (-1 not yet). */
	double From = -1.0, Till = -1.0;

private:
	AirDesk::BombEye::Shot Out;
	bool bOver = false;
	int Plane = -1;
	double Shown = 0.0, LastAir = -1.0, Span = LeastSpan, Side = 1.0; // (Side: 1 the eye right of the line to the city, -1 left)
	AirShow::Vec At, Going; // where she is, or would be had she flown on; metres an air second
	AirShow::Vec Fires;     // the middle of the fires, a little up their smoke
};
