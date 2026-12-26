#pragma once

// The film maker's hook for see-through things of one's own (Tools/land_film): what lies in the air over a frame besides
// the fight's own smoke, drawn among it, far to near, thinned softly where it meets the ground, a man or a tank, and
// lost in the haze by its distance as every other thing is.
//
// Write a .cpp of your own with these two functions and hand it to run.sh (HOOKS=my_hooks.cpp); film_hooks.cpp is the
// one used without it, and does nothing.

#include "Battle/LandGrassFire.h"
#include "Battle/LandPall.h"

#include <string>
#include <vector>

namespace LandFilm
{
	/** A place or a colour. The field's: x east, y north, z up, metres. */
	struct P3
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
	};

	/** The pictures a card may show. */
	enum class Sheet : int
	{
		Puff = -1,  // none: a soft round puff
		LandFire,   // Tools/battle_fire/T_LandFire.png: 64 pictures of flames rolling over into black smoke, twice as high as wide
		Smoke,      // Tools/sea_fire/T_SeaFire.png, lower half: two films (0 to 63, 64 to 127) of a mass of oil smoke, square
		Burst,      // Tools/land_burst/T_LandBurst.png: two films (0 to 63, 64 to 127) of a shell burst in the ground, square
		SeaFire,    // Tools/sea_fire/T_SeaFire.png, upper half: 64 pictures of an oil fire's flames, a loop, twice as high as wide
		Plume,      // Tools/land_plume/T_LandPlume.png: 64 pictures of a standing column of smoke, a loop, twice as high as wide
	};

	struct Card
	{
		P3 At;                            // its middle
		double HalfWide = 1.0, HalfHigh = 1.0; // metres
		bool bUpright = false;            // stands on end and turns about the upright only; else it faces the eye
		double Roll = 0.0;                // radians, turned in its own plane
		bool bFlip = false;               // its picture left for right

		Sheet Of = Sheet::Puff;
		double Picture = 0.0;             // which picture, its part after the point how far on to the next
		// (a smoke's or a burst's picture is lit: how much of its light comes from one side, -1 left to 1 right; how much
		// from above, 0 to 1; how far it is worn away, 0 whole to 1 gone; how brightly the fire under it lights it, 0 to 1.
		// Leave Side at 2 and the film maker takes the frame's own sun for Side and Above.)
		double Side = 2.0, Above = 0.5, Worn = 0.0, Under = 0.0;
		double Soft = 1.6;                // a puff's edge: how fast it thins outward (1 a cone, 2 and over a small soft heart)

		P3 Paint{ 0.10, 0.09, 0.08 };     // its own colour, linear light (smoke 0.02 to 0.1, dust 0.12 to 0.3)
		P3 InShade;                       // an unlit one's: its colour where its picture is in its own shade (added)
		bool bLit = true;                 // lit by the frame's sun and sky (paint times light); false: Paint is what the eye sees
		double SunShare = 0.6;            // a lit one: how much of the sun reaches it (0 in shade)
		double Alpha = 0.3;               // at its middle, 0 to 1
		double Contact = 0.5;             // metres over which it thins out before what is behind it (its softness on the ground)
		double Foot = 0.0;                // the share of its height over which it thins out downward, from its lower edge up (0 not)
		double Tips = 0.0;                // the share of its height over which it thins out upward, from its upper edge down (0 not)
		double Rims = 0.0;                // the share of its width over which it thins out at either side (0 not)
		double SootFrom = 0.0, SootTo = 0.0, SootLeft = 1.0; // a flame: its picture's red that is still soot, and all flame; what is left of soot (To 0 not)
		double From = 0.0, To = 1.0;      // how much of its picture it shows, from so far down to so far down
		double NearGone = 0.6, NearWhole = 4.0; // metres from the lens: gone and whole
		bool bHaze = true;

		// (a piece of a band in place of a card, only of Plume: its corners round from the upper left; at each, how far down the
		// picture it lies, its Side, Above and Worn and how much it hides. At is its middle.)
		bool bBand = false;
		P3 Corner[4];
		double Down[4] = {}, Sides[4] = {}, Aboves[4] = {}, Worns[4] = {}, Alphas[4] = {};
	};

	/** What a frame is, told to the hooks. */
	struct Moment
	{
		int Frame = 0;
		double Seconds = 0.0;             // of the film
		double T = 0.0;                   // battle time (a battle second is two of life's)
		double Life = 0.0;                // the effects' clock: twice T
		P3 Eye, Fwd, Right, Up;
		double TanHalf = 0.5;             // half the picture's width as a tangent
		int Wide = 0, High = 0;
		P3 Sun;                           // toward the sun
		P3 Wind;                          // metres a second of life
		P3 Haze;                          // the haze's own light at the horizon, linear, as Paint is
		double Sight = 3500.0;            // how far one sees through it, metres
		double Dark = 0.0;                // 0 day, 1 night
		double FieldWide = 3000.0, FieldDeep = 2000.0;
		std::string Battle;               // the recording's name
		const LandGrassFire::Fires* Fields = nullptr; // the corn and grass that burn (Battle/LandGrassFire); none: the row is off
		const LandPall::Pall* Pall = nullptr; // what the fight's smoke has left lying over the field (Battle/LandPall)
		double (*GroundAt)(double X, double Y) = nullptr; // the ground's height
	};

	/** Fill Out with the frame's cards (any order). */
	void Cards(const Moment& M, std::vector<Card>& Out);
	/** How thick the haze is this frame, times the battle's own (1). */
	double Haze(const Moment& M);
}
