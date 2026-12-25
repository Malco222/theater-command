// Staying with a ship (release 2, 24 December 2026; the Battle rules card's row "flyLockOn"; AIR-SCENE.md item 158). A click
// on an aircraft flies the camera with it; a burning carrier could only be seen from the strategy camera, kilometres off, or
// for the seconds her film lasted. Here a click on a ship takes the same eye (Battle/FreeEye) down to her: a drag turns it
// round her, the wheel draws it in and out, and a click on the sky or Esc lets go.
// What is here: which ship is under the pointer, where the eye first stands off her, how near it may come, and what she is
// called. The scene's side is AirBattleCamera.cpp's. Plain C++, for Unreal and the tests alike.
#pragma once

#include "Battle/AirShow.h"
#include "Battle/FreeEye.h"

#include <string>
#include <vector>

namespace AirShipStay
{
	/** The camera's one lock holds an aircraft's key or a ship's: a ship's is her id over this, higher than any aircraft's. */
	constexpr int KeyBase = 1000000;
	inline int KeyOf(int Id) { return KeyBase + Id; }
	/** The ship a lock's key is, -1 an aircraft's or none. */
	inline int IdOf(int Key) { return Key >= KeyBase ? Key - KeyBase : -1; }
	/** The ship by a lock's key, as the show has her; null for an aircraft's, or one it has not. */
	const AirShow::Ship* ShipOf(const AirShow::Show& Show, int Key);

	/** A ship on the picture, pixels: her bow and stern, how far about that line she is hers, and how far off she is. */
	struct Hull
	{
		int Id = -1;
		double BowX = 0.0, BowY = 0.0, SternX = 0.0, SternY = 0.0, About = 0.0, Depth = 0.0;
	};
	/** A ship far off is a thin line: a pointer this near it is on her. Less than an aircraft's, since a click on the sea
	 * beside a ship is a click on nothing. */
	constexpr double PickLeast = 9.0;
	/** The ship under a pixel (-1 none): the one it lies nearest the middle line of, for her size; of two alike the nearer. */
	int ShipAt(const std::vector<Hull>& Hulls, double X, double Y);

	/** The first picture of her: this many of her lengths off, so that she fills about six tenths of the picture's width,
	 * and looked down at by this many degrees; looked at this high over the sea, a share of her length. */
	constexpr double ArmLongs = 1.6, ArmLeast = 130.0, LookDown = 13.0, High = 0.06;
	/** And from this much higher where another ship lies alongside: down over that one at her. */
	constexpr double LookOver = 34.0;
	/** The eye: how near its boom may come and how far out it goes, metres; how high it stays over the sea or the land; and
	 * how far off her side and her ends it is kept. */
	constexpr double BoomNear = 40.0, BoomFar = 12000.0, OverSea = 9.0, OffSide = 28.0, OffEnds = 22.0;

	/** The boom's settings (Battle/FreeEye), for a picture this many times as wide as high. */
	FreeEye::Settings Boom(double Aspect);
	/** Where on her the eye turns about. */
	FreeEye::Vec Middle(const AirShow::Ship& Her);
	double Arm(const AirShow::Ship& Her);
	/** Where the eye is taken to be looking as the movement to her begins (FreeEye::Eye::Begin's look), from where it stands and
	 * the way it looks: the place on the sea it is on, so that the eye goes to her over the sea and not down to it and up
	 * again; as far off as she is where it looks at the sky. */
	FreeEye::Vec LooksAt(const AirShow::Ship& Her, const FreeEye::Vec& Eye, const FreeEye::Vec& Way);
	/** How near her middle the eye may come where it looks along this heading and this far down (radians): she is long and
	 * narrow, so close in off her side, further off past her ends, and over her masts from above. */
	double Clear(const AirShow::Ship& Her, double Heading, double Tilt);
	/** The same for an eye on its way from one heading and tilt to those he wants: the boom has to have grown before the eye
	 * comes round her bow, so what lies a third of a right angle and more ahead counts already (it costs little off her side). */
	double KeptOff(const AirShow::Ship& Her, const FreeEye::Eye& Eye);
	/** How the eye first looks at her, radians. */
	struct View
	{
		double Heading = 0.0, Tilt = 0.0;
	};
	/** As near the side it comes from as may be, but with her length across the picture and not end on, never down wind of
	 * her, where her smoke goes, nor with another ship or a hill between; and rather her sunlit side. Sun the way to the sun
	 * (none: no matter), Wind the way the wind goes. */
	View ViewOf(const AirShow::Show& Show, const AirShow::Ship& Her, const AirShow::Vec& Eye, const AirShow::Vec& Sun, const AirShow::Vec& Wind);
	/** What stands between her and an eye Off metres off along Way (a level unit way from her), looking down by Tilt: 1 for
	 * each other ship that hides some of her, 1 for each place a hill does; 0 nothing. */
	int Hidden(const AirShow::Show& Show, const AirShow::Ship& Her, const AirShow::Vec& Way, double Off, double Tilt);

	/** What she is called, her parts joined: "Akagi", "aircraft carrier" and, once it has been seen, "hit" or "lost" (Seen 1
	 * or 2, AirDesk::Desk::ShipSeen). A ship without a name is "Destroyer". */
	std::string Words(const AirShow::Ship& Her, int Seen, const std::string& Join);
}
