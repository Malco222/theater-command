// Which way the strategy camera looks at a fight between fighters (release 2, the Battle rules card's row "flyFightView",
// "The camera looks into the fight"; AIR-SCENE.md item 203; Brian, 25 and 26 December 2026: "i want the air battles to be
// grand and epic feeling", "more realistic, and dramatic battles").
//
// AirHold (item 146) says what the camera holds and how near it stands; which way it looks was the player's own turn, the
// raid's course until he drags it. Over bombers in their box that is right. With a fighter squadron followed it is not: its
// aircraft are strewn over kilometres, the one looked at has one or two others by it, and behind her lay empty cloud
// whichever way the camera happened to point, in a battle of hundreds (24 December 2026, the Mac's own picture of a raid on
// the Rhineland: two Curtisses and a cloud deck). Here the camera goes round to the side of her from which the most of the
// battle is behind her: the bombers in their box, the others' fights, those going down.
//  - It starts there, whenever the picture is cut to a fighter anyway: a squadron he takes up, another of its aircraft.
//  - While it holds her it stays, and goes round again only when another way has been much better for a while, slowly, as
//    a camera carried round her.
//  - His hand on the camera ends it: the way he turns it is the way it looks, until the picture is next cut.
// What it gives is a turn and a tilt to be laid over his own (AAirBattle::Yaw and Pitch), which stay as he left them; over
// bombers, or with the row off, none. Plain C++, for Unreal and the tests alike.
#pragma once

#include "Battle/AirShow.h"

#include <vector>

class AirView
{
public:
	/** An aircraft counts for something in the picture from so many pixels across (of 1920), and in full from so many. */
	static constexpr double LeastPixels = 5.0, FullPixels = 60.0;
	/** The ways tried: all round, so many degrees apart (near the way it has, half that), each at every one of the tilts
	 * (degrees, up). */
	static constexpr double Apart = 15.0;
	static constexpr double Tilts[4] = { -20.0, -12.0, -6.0, 0.0 };
	/** Each degree of turning away from where it looks costs so much of a way's worth, up to half a turn's: of two sides as
	 * good, the nearer. */
	static constexpr double TurnCost = 0.15 / 180.0;
	/** Another way must be so many times as good for so many real seconds before the camera goes round to it, and his hand
	 * off the camera for so many; how often it looks round (real seconds). */
	static constexpr double Better = 1.6, BetterS = 4.0, LookS = 0.5;
	/** And so long at the least it stays the way it last went round to, or started (real seconds). With all but nothing behind
	 * her (a worth under Bare, she herself about 1) it waits only so long, and stays only so long. */
	static constexpr double StayS = 15.0, Bare = 2.5, BareBetterS = 1.5, BareStayS = 5.0;
	/** Meanwhile it goes slowly with what it looks at, as a man at a camera does: to a way at most so far from the one it has,
	 * once that is so many times as good, at so many degrees a real second at the most. */
	static constexpr double DriftWide = 22.5, DriftBetter = 1.1, DriftMost = 3.0;
	/** A ship under attack counts as an aircraft so far across (metres), for so much; and a way with the sun in the picture
	 * is worth so much of itself. */
	static constexpr double ShipM = 150.0, ShipCounts = 2.0, SunCounts = 0.8;
	/** How fast it goes round at the most, degrees a real second, and how soon it is up to that (seconds). */
	static constexpr double TurnMost = 9.0, TurnEase = 1.6;

	struct Told
	{
		double Real = 0.0;        // real seconds since the last frame
		int Plane = -1;           // the fighter held (AirHold::Aim::Plane; -1: a formation, or nothing)
		bool bCut = false;        // the picture is cut this frame
		bool bHand = false;       // his hand is on the camera this frame
		double Yaw = 0.0, Pitch = -12.0; // his own turn and tilt, degrees
		double Away = 800.0;      // how far off the eye stands, metres
		AirShow::Vec Look;        // where it looks
		std::vector<AirShow::Vec> Ships; // the ships afloat, where they are
		AirShow::Vec Sun;         // toward the sun (none by night, or not known: length 0)
	};
	struct Turn
	{
		double Yaw = 0.0, Pitch = 0.0; // degrees, to be laid over his own
	};

	const Turn& Step(const std::vector<AirShow::PlaneOut>& Planes, const Told& Now);
	/** What there is to see behind her from this side: the sum over the aircraft and the ships in the picture of how large
	 * each is in it, those near its edge for less; one going down or firing for more. */
	static double Worth(const std::vector<AirShow::PlaneOut>& Planes, const Told& Now, double Yaw, double Pitch);
	/** For the log and the tests: how often it has gone round while it held her. */
	int Rounds = 0;

private:
	Turn Out, Want;
	double VelYaw = 0.0, VelPitch = 0.0, BetterFor = 0.0, Since = 0.0, Stood = 0.0;
	bool bHis = false, bStarted = false, bGoing = false;
	/** The best of the ways tried within so many degrees of the one it has (From, Tilted: the compass's degrees, and up), that
	 * one unless another is better; and what it is worth. */
	static Turn Best(const std::vector<AirShow::PlaneOut>& Planes, const Told& Now, double From, double Tilted, double Within, double Step, double& OutWorth);
};
