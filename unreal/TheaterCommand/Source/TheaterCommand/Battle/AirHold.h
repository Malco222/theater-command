// What the strategy camera holds when nothing is chosen, and how near it stands (release 2, the Battle rules card's row
// "flyHoldFight", "The camera keeps to the fight"; AIR-SCENE.md item 146; Brian, 24 December 2026: "easy and fun yet
// realistic like I'm watching a World War II movie").
//
// Before, with no squadron in hand, it looked at the thickest crowd of all the aircraft that were fighting, wherever that
// was. As the fighters came to outnumber the bombers it left the bombers for them, and fighters in a fight are strewn over
// kilometres: the picture was cloud with one to three specks in it (over Bremen for a minute as the raid came in, over
// Midway for more than a minute at a time, with the Lancasters by day from their bombs to the battle's end). Here it holds
// one thing at a time:
//  - a bomber formation, for as long as it has its bombs to drop or the enemy's fighters are at it, his own before the
//    other side's, framed as near as its aircraft all fit;
//  - else, where there is more to see, one fighter and those about it, the one with the most others near it, the enemy's
//    counting for more, framed as near as they fit.
// It keeps to what it holds until that is gone or something else has been much better for a while, comes back to the
// formation it held when a shot of the game's own (the bombs, the look back, a ship's end) is over, and never leaves it for
// a new one while his hand is on the camera. A squadron he follows or has in hand stays his: of a fighter squadron, the same
// law picks which of its aircraft to look at, the one with company.
// Plain C++, for Unreal and the tests alike: it says which aircraft to look at and how far off to stand; the easing of both
// is AirDesk::Overview's as before.
#pragma once

#include "Battle/AirShow.h"

#include <map>
#include <set>
#include <vector>

class AirHold
{
public:
	/** A formation: its aircraft within so many spans of one of them (never more than BoxM metres, never less than half of
	 * it: a dozen heavy bombers, or as many dive bombers, which are half their size), and the fewest that make one. */
	static constexpr double BoxSpans = 15.0, BoxM = 450.0;
	static constexpr int BoxLeast = 3;
	/** In a stream by night one looked at is let go of so many times as far out as one is taken in. */
	static constexpr double Loose = 1.5;
	/** The enemy's fighters count as at it within this of any of its aircraft (metres). */
	static constexpr double AtItM = 800.0;
	/** The aircraft about a fighter that is looked at (metres). */
	static constexpr double KnotM = 260.0;
	/** A fight worth leaving a formation for has so many aircraft about the fighter looked at (she and those within KnotM);
	 * with fewer it is a duel, two or three specks, and counts no more than Duel. His own bombers homeward and left alone
	 * count at least Homeward: more than any duel, less than a fight (24 December 2026, the Mac over Bremen: after the bombs
	 * and again after the look back twelve seconds of two far fighters, and only then the bombers). */
	static constexpr int FightLeast = 5;
	static constexpr double Duel = 3.0, Homeward = 4.6;
	/** Real seconds something else must have been better, by Better times, before it is gone over to; and the fewest a
	 * thing is held, unless it is gone or the fight about it has come down to a duel. */
	static constexpr double BetterS = 4.0, HeldS = 12.0, Better = 1.5;
	/** (bPart) A fight between fighters must have been better than a formation so long before it is gone over to. */
	static constexpr double FightS = 8.0;
	/** The same with a fighter squadron followed: its aircraft are strewn wide, each with a fight of its own, and he looks
	 * for one pilot's fight, not a tour of them. */
	static constexpr double OwnBetterS = 8.0, OwnHeldS = 30.0;
	/** With the row "flyFightView": what an aircraft of any kind counts for behind one of the squadron he follows, by how
	 * large it would be in a picture of her (from DeepLeast to DeepFull pixels of 1920, the eye DeepAway metres off her), on
	 * the side of her where there is most of it; looked at every so many real seconds. */
	static constexpr double Deep = 0.6, DeepLeast = 8.0, DeepFull = 60.0, DeepAway = 350.0, DeepS = 0.25;
	/** Real seconds since his hand was last on the camera before it may leave what it holds for something better. */
	static constexpr double QuietS = 6.0;
	/** A change to something farther off than this is a cut, not a sweep across empty sky (metres). */
	static constexpr double CutM = 900.0;
	/** (bPart) Over to others altogether, so many times farther off than it stands from them: a cut too. */
	static constexpr double OtherAways = 1.5;
	/** How much of the picture what is held may fill, across and up; and how large an aircraft may be in it, in pixels of
	 * a picture 1920 across (it never stands nearer than that, nor farther off than the old framing). */
	static constexpr double Fill = 0.72, MostPixels = 130.0;
	/** So many of those held, by how near they are to its middle, fit the picture; the rest may be left at its edge or
	 * outside it. Fewer homeward, their bombs gone: the wounded fall behind there, and the picture drew out after them
	 * until all of them were specks (24 December 2026, the Mac over Bremen: seven bombers, two or three of them trailing). */
	static constexpr double Fits = 0.75, FitsHomeward = 0.6;
	/** (bPart) One flies with another that is within so many of its spans of it, never less than so many metres; those looked at
	 * together so far are so many times as slow to part; and another part has to have so many times as many aircraft. */
	static constexpr double PartSpans = 5.5, PartM = 110.0, PartLoose = 1.3, PartMore = 1.5;
	/** (bPart) Where no three fly that near one another, as in a stream by night, those who come nearest to it: so much wider each
	 * time it is tried. And of bombers strewn too wide to be a formation at all, one with those about her counts for so much, the
	 * other side's for Theirs of it: more than any duel, less than a fight. */
	static constexpr double PartWiden = 1.4, Lone = 3.7, Theirs = 0.85;
	/** Where they are that loose the middle of them is empty sky, so the look is on one of them, with the others about her: she
	 * so many pixels of 1920, until three have flown near one another for BetterS; one of the others counts whole from AboutPixels. */
	static constexpr double LonePixels = 100.0, AboutPixels = 45.0;
	/** (bPart) A formation's middle stays with the one it was found about until fewer than so much of the most are about her: of
	 * fifteen torpedo planes in a line abreast every one had as many beside it as the next, and the look ran up and down it. */
	static constexpr double MidKeep = 0.75;

	struct Told
	{
		double Real = 0.0;       // real seconds since the last frame
		double QuietFor = 1e9;   // real seconds since his hand was last on the camera
		int MySide = 0;
		int Only = -1;           // the squadron he follows (-1: none, the camera's own choice)
		/** The way the strategy camera looks, degrees as the scene has them turned to the show's: clockwise from north, and
		 * up. */
		double Heading = 0.0, Pitch = -12.0;
		bool bCut = false;       // the strategy camera starts afresh (the battle's start, or a shot of the game's own is over)
		/** (The row "flyFightView", AirView) Of the squadron he follows, the aircraft with the most of the battle about it
		 * is worth more, not only the one with the most others at arm's length. False: as it was. */
		bool bDeep = false;
		/** (The row "flyRoam") A formation that flies in two parts, one high over the other, is looked at by its larger part: with
		 * both in the picture it was nothing but clouds, a handful of specks at the top and at the bottom of it (26 December
		 * 2026, Bremen after the bombs). And bombers strewn too wide to make a formation are still looked at, one with those about
		 * her: it held a lone fighter for most of a minute with nine of them up (the same day, Berlin by night). And it goes over
		 * less often: from one duel to the next where the sky holds nothing else, and from a formation to a fight. False: as it was. */
		bool bPart = false;
	};
	struct Aim
	{
		std::set<int> Keys;      // the aircraft looked at (none: nothing up to hold)
		double Away = -1.0;      // how far off to stand at the player's own zoom, metres (-1: as the old framing has it)
		bool bCut = false;       // it has gone over to something far off this frame
		int Group = -1;          // the formation held, or the fighter's squadron
		int Plane = -1;          // the fighter held (-1: a formation)
	};

	const Aim& Step(const std::vector<AirShow::PlaneOut>& Planes, const std::map<int, AirShow::Group>& Groups, const Told& Now);
	/** For the log and the tests: how often it has gone over to something else. */
	int Changes = 0;

private:
	struct Find
	{
		int Group = -1, Plane = -1;
		double Worth = 0.0, Reach = BoxM; // (Reach: how far round At its aircraft are looked at, metres)
		/** (A stream by night, Group::Dark: each bomber flies her own way, so its thickest part is another from one frame to
		 * the next) The bomber the look stays with while she is up and has company, else -1. */
		int Lead = -1;
		/** (bPart) The one its thickest part was found about: kept for as long as nearly as many are about her as about any
		 * other, and she lost, the nearest to where she was. */
		int Mid = -1;
		AirShow::Vec At;
	};
	const Aim& Pick(const std::vector<AirShow::PlaneOut>& Planes, const std::map<int, AirShow::Group>& Groups, const Told& Now);
	Aim Out;
	Find Held;
	std::set<int> Last; // (those looked at a frame ago, and the middle of them)
	AirShow::Vec LastMid;
	std::set<int> Mates; // (those about her that were looked at in the last frame: let go of only a good way farther out)
	double HeldFor = 0.0, BetterFor = 0.0;
	/** (bDeep) What there is to see behind each of the squadron he follows, by its key, and how long till it is looked at again. */
	std::map<int, double> Behind;
	double DeepIn = 0.0;
	std::set<int> Kept; // (bPart) those looked at in the last frame, and how wide they were taken together
	double KeptWide = 1.0;
	int With = -1; // (bPart) the one the look is on where they fly too loose to be looked at together, and how long they no longer do
	double PartFor = 0.0, LonelyFor = 0.0; // (and how long nobody has been about her)
	AirShow::Vec WithAt;
	/** Those of In that fly together, the larger part; true where three or more fly near one another, false where that took a wider look. */
	bool Part(std::vector<const AirShow::PlaneOut*>& In);
	static double LoneAway(const AirShow::PlaneOut& Her);
	/** How many of the others are in a picture of her alone, each by how large it is there. */
	double About(const AirShow::PlaneOut& Her, const std::vector<const AirShow::PlaneOut*>& Of, const Told& Now) const;
	void Alone(const std::vector<const AirShow::PlaneOut*>& Round, const std::vector<const AirShow::PlaneOut*>& In, bool bPart, const Told& Now);
	void Look(const std::vector<const AirShow::PlaneOut*>& Up, const Told& Now);
	Find Best(const std::vector<const AirShow::PlaneOut*>& Up, const std::map<int, AirShow::Group>& Groups, const Told& Now, Find& OutHeld) const;
	double Fit(const std::vector<const AirShow::PlaneOut*>& In, const Told& Now) const;
};
