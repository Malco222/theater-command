#pragma once

#include "Battle/DeepSound.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

/**
 * The guns of men and aircraft, and two aircraft running into each other, heard deeper (the ship list's row "armsound",
 * -TheaterArmsSound), in plain C++ so that the cloud test (Tools/arms_sound) reads what the game reads.
 *
 * Nearly all of it is Content/Data/Sound/mix-arms.json laid over the mix (Battle/BattleMix.h): the land's rifles and
 * machine guns only change the names on lists the ground battle already picks from. What the air battle needs besides is
 * here: its guns' takes picked in turn, where today's mix has one take for each kind of gun; the crash of two aircraft
 * (air.collide), a moment that has no sound today; and how a gun's burst ends (air.gunEnds), its last rounds and what the
 * air gives back, where it was only cut off (Brian, 26 December 2026: "the gun ends abruptly sometimes").
 */
namespace ArmsSound
{
	struct Air
	{
		/** A gun's burst as it was last heard: what its end is picked from (null: nothing, it is cut off as before), its
		 * barrels' power together, and whether it was laid at the eye (the ridden aircraft's own guns). */
		struct Burst
		{
			const DeepSound::Choice* End = nullptr;
			double Power = 1.0;
			bool bOwn = false;
		};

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
			const LandJson::Json& Last = Mix["air"]["gunEnds"];
			Firing.clear();
			Ends = DeepSound::ReadChoices(Last);
			EndsWithin = std::max(0.0, Last["within"].Num(EndsWithin));
			EndsMost = std::max(0, Last["most"].Int(EndsMost));
			EndsLast = std::max(0.0, Last["lasts"].Num(EndsLast));
			for (const auto& One : Ends) DeepSound::NamesInto(One.second, Takes);
		}

		/** What the end of a gun's burst is picked from, by what fires and how it is mounted, as the mix's lists of the bursts
		 * themselves are (air.gunsByCalibre); null for a gun with none. */
		const DeepSound::Choice* EndOf(const std::string& What, const std::string& How) const
		{
			const char* Kind = What == "cannon20" || What == "aa25" || What == "aa40" ? "cannon"
				: What == "hmg" ? (How == "fixed" ? "wing" : How == "turret" ? "turret" : "handHeld")
				: How == "hand" ? "handHeldRifle" : "rifle";
			const auto Found = Ends.find(Kind);
			return Found != Ends.end() ? &Found->second : nullptr;
		}

		/** A take of a gun's burst has begun and is heard. */
		void Fires(int Gun, const std::string& What, const std::string& How, double Power, bool bOwn)
		{
			if (!Ends.empty()) Firing[Gun] = { EndOf(What, How), Power, bOwn };
		}

		/** A gun has let go of its trigger, its burst still sounding (bSounding) Metres from the ear, at Now: whether its end
		 * is heard, and how. The ridden aircraft's own always is; another's within `within` metres, while fewer than `most`
		 * others still ring. The last guns to stop have twice the room, and the very last always rings: no other fires on
		 * over their end. */
		bool Rings(int Gun, bool bSounding, double Metres, double Now, Burst& Out)
		{
			const auto Found = Firing.find(Gun);
			if (Found == Firing.end()) return false;
			Out = Found->second;
			Firing.erase(Found);
			if (!bSounding || !Out.End) return false;
			if (Out.bOwn) return true;
			Ringing.erase(std::remove_if(Ringing.begin(), Ringing.end(), [this, Now](double Began) { return Now - Began >= EndsLast; }), Ringing.end());
			const int Room = static_cast<int>(Firing.size()) < EndsMost ? EndsMost * 2 : EndsMost;
			if (Metres > EndsWithin || (!Firing.empty() && static_cast<int>(Ringing.size()) >= Room)) return false;
			Ringing.push_back(Now);
			return true;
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
		std::map<std::string, DeepSound::Choice> Ends;
		double EndsWithin = 700.0, EndsLast = 1.0;
		int EndsMost = 4;
		std::map<int, Burst> Firing;
		std::vector<double> Ringing; // (when each began, real seconds)

		void Add(const LandJson::Json& J)
		{
			const std::vector<std::string> Names = DeepSound::NamesOf(J);
			Takes.insert(Takes.end(), Names.begin(), Names.end());
		}
	};
}
