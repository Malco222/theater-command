// Which way the strategy camera looks at a fight between fighters (release 2, the Battle rules card's row "flyFightView",
// "The camera looks into the fight"; AIR-SCENE.md item 210; Brian, 25 and 26 December 2026: "i want the air battles to be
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
// With the row "flyRoam" (item 212) a bomber formation is begun on the same way, each time the picture is cut to it: from the
// side with the most of the fight about it, the other side's fighters counting for more (26 December 2026, the air battle
// playtest: over a box held an enemy fighter large enough to be one was in the picture a fifth of the time, though half the
// time some were within 600 metres of it). It does not go round a formation, and once his hand has turned the camera his own
// way is kept for formations for the whole of the battle.
// And the fighter held stays in the picture (Keep): the look is on the middle of her and those about her, and she herself, who
// turns hardest, was out of the picture a tenth of the time and at its edge another tenth (26 December 2026, twelve recorded
// raids). Past the inner half of it the look goes along with her, softly, so that she never comes to its edge.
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
	/** (Over a formation) The other side's fighters count for so many times as much, the light on those seen for so much of the
	 * whole, and another way than his own must be so many times as good. */
	static constexpr double FoeCounts = 3.0, LightCounts = 0.2, BoxBetter = 1.25;
	/** And they count where they will be about it so many air seconds on: they are through a formation in five. */
	static constexpr double SoonS[4] = { 0.0, 1.5, 3.0, 5.0 };
	/** How fast it goes round at the most, degrees a real second, and how soon it is up to that (seconds). */
	static constexpr double TurnMost = 9.0, TurnEase = 1.6;

	/** How far from the picture's middle she may be before the look begins to go with her, and what she never comes past, across
	 * and up (1: the picture's edge; up and down less, for the cards and words along its foot); how soon the look is with her
	 * (real seconds), and how fast it goes after her at the most, half pictures a real second. */
	static constexpr double KeepFrom = 0.45, KeepAcross = 0.75, KeepUp = 0.68, KeepS = 0.35, KeepMost = 1.2;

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
		/** (The row "flyRoam") A formation is held, to be begun on from the side with the most of the fight about it; and
		 * whose the camera's is. False: over a formation his own way of looking, as it was. */
		bool bBox = false;
		int Side = 0;
	};
	struct Turn
	{
		double Yaw = 0.0, Pitch = 0.0; // degrees, to be laid over his own
	};

	const Turn& Step(const std::vector<AirShow::PlaneOut>& Planes, const Told& Now);
	/** What there is to see behind her from this side: the sum over the aircraft and the ships in the picture of how large
	 * each is in it, those near its edge for less; one going down or firing for more. */
	static double Worth(const std::vector<AirShow::PlaneOut>& Planes, const Told& Now, double Yaw, double Pitch);
	/** How far the look is moved off where it would be (Now.Look, her own Keep not in it) so that she stays in the picture: Yaw,
	 * Pitch and Away as the picture is drawn. None over a formation, and where she is well inside it; whole at once on a cut. */
	const AirShow::Vec& Keep(const std::vector<AirShow::PlaneOut>& Planes, const Told& Now);
	/** What it was moved by in the last frame; and none, where the look is somebody else's. */
	const AirShow::Vec& Kept() const { return Moved; }
	void KeepNone() { Moved = MovedVel = AirShow::Vec(); }
	/** For the log and the tests: how often it has gone round while it held her. */
	int Rounds = 0;

private:
	Turn Out, Want;
	AirShow::Vec Moved, MovedVel; // (Keep)
	double VelYaw = 0.0, VelPitch = 0.0, BetterFor = 0.0, Since = 0.0, Stood = 0.0;
	bool bHis = false, bHisBox = false, bStarted = false, bGoing = false;
	/** The aircraft about a formation as they fly on beside it, each fighter once for every one of SoonS. */
	static std::vector<AirShow::PlaneOut> Soon(const std::vector<AirShow::PlaneOut>& Planes, const Told& Now);
	/** The best of the ways tried within so many degrees of the one it has (From, Tilted: the compass's degrees, and up), that
	 * one unless another is better; and what it is worth. */
	static Turn Best(const std::vector<AirShow::PlaneOut>& Planes, const Told& Now, double From, double Tilted, double Within, double Step, double& OutWorth);
};
