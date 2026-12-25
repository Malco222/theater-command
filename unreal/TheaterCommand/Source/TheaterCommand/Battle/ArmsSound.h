#pragma once

#include "Battle/DeepSound.h"

#include <string>
#include <vector>

/**
 * The guns of men and aircraft, and two aircraft running into each other, heard deeper (the ship list's row "armsound",
 * -TheaterArmsSound), in plain C++ so that the cloud test (Tools/arms_sound) reads what the game reads.
 *
 * Nearly all of it is Content/Data/Sound/mix-arms.json laid over the mix (Battle/BattleMix.h): the land's rifles and
 * machine guns only change the names on lists the ground battle already picks from. What the air battle needs besides is
 * here: its guns' takes picked in turn, where today's mix has one take for each kind of gun, and the crash of two aircraft
 * (air.collide), a moment that has no sound today.
 */
namespace ArmsSound
{
	struct Air
	{
		/** The mix has the row's block for the air (air.gunsByCalibre.inTurn); false, and nothing below, with the row off. */
		bool bOn = false;
		/** Two aircraft touching: the takes near and far. */
		DeepSound::Choice Collide;
		/** No two crashes closer together than this, seconds: the two aircraft of one collision are lost in the same moment. */
		double CollideGap = 1.0;
		/** When the last was heard, real seconds. */
		double CollidedAt = -1e9;

		void Read(const LandJson::Json& Mix)
		{
			const LandJson::Json& Guns = Mix["air"]["gunsByCalibre"];
			bOn = Guns["inTurn"].Truth(false);
			if (!bOn) return;
			Collide = DeepSound::ReadChoice(Mix["air"]["collide"]);
			CollideGap = std::max(0.0, Mix["air"]["collide"]["gap"].Num(CollideGap));
			for (const char* Kind : { "wing", "turret", "handHeld" }) Add(Guns["heavy"][Kind]);
			Add(Guns["cannon"]["take"]);
			Add(Guns["rifle"]["takes"]);
			Add(Guns["handHeldRifle"]["takes"]);
			Add(Mix["air"]["roundsHit"]["takes"]);
			DeepSound::NamesInto(Collide, Takes);
		}

		/** Which of a gun's takes is due: the next one each time a take begins, whichever gun it is, so no gun plays one
		 * twice running and two guns side by side do not play the same. With the row off Else, today's pick. */
		int Next(int Else) { return bOn ? Turn++ : Else; }

		/** Whether a way down is a crash with another aircraft ("struck" the one run into, "collide" the one that ran into
		 * it), due to be heard now. The caller marks CollidedAt once it is. */
		bool Crashes(const std::string& How, double Now) const
		{
			return bOn && (How == "struck" || How == "collide") && Now - CollidedAt >= CollideGap;
		}

		/** Every take the row's block names, to be fetched before the battle opens. */
		std::vector<std::string> Takes;

	private:
		int Turn = 0;

		void Add(const LandJson::Json& J)
		{
			const std::vector<std::string> Names = DeepSound::NamesOf(J);
			Takes.insert(Takes.end(), Names.begin(), Names.end());
		}
	};
}
