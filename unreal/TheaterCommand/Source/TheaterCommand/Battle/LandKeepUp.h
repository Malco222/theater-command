#pragma once

#include "Battle/LandCommand.h"
#include "Battle/LandFeed.h"

#include <vector>

/**
 * The general's view that keeps up with the battle (release 2, the land rule row `keepup`; Brian, 24 December 2026 12:37Z:
 * "making sure the gameplay during the battles is easy and fun yet realistic like I'm watching a World War II movie", and 26
 * December 00:26Z: "make it fun and easy to play"), plain C++: it says which place his view should look at, and
 * LandGeneralEye flies there (Input::bFollowAt). Tools/land_live/keepup.sh is its cloud test.
 *
 * Why: the opening shot comes down behind a part of his line and stays there. The line walks off, and after a minute and a
 * half of a battle drawn in the cloud he looked at an empty field with every unit's name at the screen's edge.
 *
 * Like a cameraman who walks with one company: he keeps it in the lower part of his picture with the ground it goes to, or
 * the enemy it is fighting, over it, and goes over to another when that one has the fight and his own has none, when his own
 * is gone, or when he has filmed one fight long enough and there is another; and never while the player has his hand on
 * the mouse.
 *
 * It moves the view and nothing else: no order is given and no unit is taken in hand.
 */
namespace LandKeepUp
{
	/** One of his units, or an enemy unit he sees, where his screen shows it. */
	struct Unit
	{
		int Id = -1;
		double X = 0.0, Y = 0.0;
		bool bMine = true;
		/** In a fight, and with whom (-1: not said). */
		bool bFighting = false;
		int Against = -1;
		/** How much of a picture it makes (LandGeneralEye::OpenWorth). */
		double Worth = 1.0;
	};

	/** His units that may lead the view (not his guns and mortars far back, none that runs or is gone) and the enemy's he sees,
	 * as the clipboard shows them at a battle time. */
	std::vector<Unit> Read(const LandFeed::Recording& Rec, const std::vector<LandCommand::Tag>& Tags, double Battle);

	struct Settings
	{
		/** Units this near one another make one place, less the further off, metres; and of those only the ones this near the
		 * unit it goes with, as a share of the look ahead (Step), shift the picture: the rest would not fit in it. */
		double Reach = 220.0, Fits = 1.5;
		/** A unit in a fight draws the view so many times as much as one on the march. */
		double Fight = 6.0;
		/** Another place must draw it so many times as much, for so long (battle seconds), and it stays with one company at
		 * least so long (battle seconds). After so long with one fight another nearly as good will do, not the one before. */
		double Better = 1.5, Sure = 3.0, Stays = 15.0, Long = 45.0, Nearly = 0.75;
		/** How fast the place moves by itself (a critically damped spring's rate), its fastest and hardest, metres a real
		 * second and a second squared; and on the way to a unit he asked for. */
		double Ease = 0.9, Fastest = 130.0, Push = 120.0;
		double AskedEase = 2.4, AskedFastest = 320.0, AskedPush = 500.0;
	};

	class Keeper
	{
	public:
		/** From here on the view keeps up, from where it looks now. */
		void Begin(double LookX, double LookY);
		/** His own hand has the view. */
		void LetGo() { bOn = false; }
		bool IsOn() const { return bOn; }
		/** He asked to see this unit (N, Tab, a card): it goes there, and stays with it or the one of his nearest to it. */
		void Take(int Unit);
		/** One frame. AheadX, AheadY: how far before its company the view looks, the way it faces, metres of the field (so that
		 * the men stand in the lower part of the picture and the ground before them above: LandGeneralEye::AheadOf). bHandsOff:
		 * he has touched nothing for a while, and it may go over to another company. */
		void Step(const std::vector<Unit>& Units, double AheadX, double AheadY, double Battle, double Real, bool bHandsOff);

		/** Where the view should look, field metres; false while it is off or knows no place yet. */
		bool Place(double& OutX, double& OutY) const;
		/** The place's number for the view (LandGeneralEye::Input::FollowAtId): a new one each time it begins. */
		int Number() const { return Count; }
		/** The unit it goes with, -1 none; and how often it has gone over to another by itself. */
		int With() const { return Lead; }
		int Changes() const { return Changed; }

		Settings Set;

	private:
		bool bOn = false, bPlaced = false, bAsked = false;
		int Count = 0, Lead = -1, Before = -1, Changed = 0, Rival = -1;
		double Since = -1e9, RivalSince = 0.0;
		double X = 0.0, Y = 0.0, Vx = 0.0, Vy = 0.0, WantX = 0.0, WantY = 0.0;
	};
}
