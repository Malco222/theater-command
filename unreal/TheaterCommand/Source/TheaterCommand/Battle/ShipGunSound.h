#pragma once

#include "Battle/DeepSound.h"
#include "Battle/ShipGuns.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

/**
 * A ship's light guns at the aircraft, heard (part of the ship list's row "deepsound"; Brian, 25 December 2026: "how about
 * the machine gun fire from the ships"), decided in plain C++ so that the cloud test (Tools/deep_sound) hears what the
 * game hears.
 *
 * Today every light gun aboard, 20 to 40 mm, plays the same two thirds of a second end to end. Here each size of gun has
 * recordings of its own (the deep mix's "shipLightGuns"), several, a few seconds of firing each, never one just heard, a
 * far one past farFrom: played whole, the next begun as its firing ends (its part), so that the last one's ring runs out
 * under it. A ship's guns of one kind are one battery (ShipGuns::HeardKey) while any of its streams fires. What is heard
 * of it crosses the water at 343 metres a second, its beginning and its end alike, and an end shorter than Linger is no
 * end: one mount hands over to the next. The nearest Most batteries are heard, each softer by the many nearer ones.
 *
 * With the row off, or "on" false, bOn stays false and today's takes play. Its dice are its own, never the battle's; its
 * clock is the listener's own seconds.
 */
namespace ShipGunSound
{
	using LandJson::Json;

	/** A take to begin now: whose (the battery), at what level and where (as the scene gave it). */
	struct Cue
	{
		int Battery = 0;
		std::string Take;
		double Db = 0.0, X = 0.0, Y = 0.0, Z = 0.0;
	};

	class Guns
	{
	public:
		bool bOn = false;
		std::string Family = "air_guns";
		/** How fast a take is let go when the guns stop (seconds). */
		double FadeOut = 0.35;
		DeepSound::Picker Dice;

		void Read(const Json& J)
		{
			Kinds.clear();
			Parts.clear();
			Batteries.clear();
			Held[0] = Held[1] = -1;
			bOn = false;
			if (!J.IsObject() || !J["on"].Truth(false)) return;
			Family = J["family"].Str(Family.c_str());
			FadeOut = std::clamp(J["fadeOut"].Num(FadeOut), 0.02, 3.0);
			SlowUnder = J["aa20Under"].Num(SlowUnder);
			Reach = std::max(0.0, J["reach"].Num(Reach));
			Most = std::clamp(J["most"].Int(Most), 1, 32);
			Softer = std::max(0.0, J["softer"].Num(Softer));
			Softest = std::max(0.0, J["softest"].Num(Softest));
			for (const char* Name : { "aa40", "aa25", "aa20" })
			{
				Kind One;
				One.Takes = DeepSound::ReadChoice(J[Name]);
				One.FarDb = std::clamp(J[Name]["farDb"].Num(One.Takes.Db), -60.0, 24.0);
				if (!One.Takes.Takes.empty()) Kinds[Name] = std::move(One);
			}
			const Json& Of = J["part"];
			for (size_t K = 0; K < Of.Keys.size() && K < Of.Values.size(); ++K) Parts[Of.Keys[K]] = std::max(0.0, Of.Values[K].Num(0.0));
			bOn = !Kinds.empty();
		}

		/** Every take named, once each: fetched as the battle opens, so that none is in the fight. */
		std::vector<std::string> Names() const
		{
			std::vector<std::string> Out;
			for (const auto& One : Kinds) DeepSound::NamesInto(One.second.Takes, Out);
			std::sort(Out.begin(), Out.end());
			Out.erase(std::unique(Out.begin(), Out.end()), Out.end());
			return Out;
		}

		/** Whether a light gun of this kind (ShipGuns::KindSlot) is heard here; else today's take plays. */
		bool Plays(int Slot) const
		{
			if (!bOn || (Slot != 1 && Slot != 2)) return false;
			signed char& Known = Held[Slot - 1]; // (asked for every stream in every frame: looked up once)
			if (Known < 0)
			{
				const Kind* One = KindFor(Slot, 0.0);
				Known = One && (!Dice.Has || std::any_of(One->Takes.Takes.begin(), One->Takes.Takes.end(), Dice.Has)) ? 1 : 0;
			}
			return Known > 0;
		}

		/** A stream fires (told each frame while it does), its rounds at Mv metres a second, Metres from the ear. Faster: how many times the battle's own pace. */
		void Fire(int Key, int Slot, double Mv, double X, double Y, double Z, double Metres, double Now, double Faster)
		{
			Battery& Of = Batteries[ShipGuns::HeardKey(Key, Slot)];
			Of.Slot = Slot;
			Of.Mv = Mv;
			Of.X = X;
			Of.Y = Y;
			Of.Z = Z;
			Of.Metres = Metres;
			Of.Late = Metres > 150.0 ? std::min(Metres / 343.0, 8.0) / std::max(0.25, Faster) : 0.0;
			Of.TellAt = Now;
			Of.Streams.insert(Key);
			if (!Of.bFires)
			{
				Of.bFires = true;
				Turn(Of, Now, true);
			}
		}

		/** A stream's trigger let go. */
		void Stop(int Key, double Now)
		{
			for (auto& One : Batteries)
			{
				Battery& Of = One.second;
				if (!Of.Streams.erase(Key) || !Of.Streams.empty() || !Of.bFires) continue;
				Of.bFires = false;
				Turn(Of, Now, false);
			}
		}

		/** One frame: the takes to begin now into Play, and the batteries whose take is to be let go into Hush. */
		void Frame(double Now, std::vector<Cue>& Play, std::vector<int>& Hush)
		{
			std::vector<std::pair<double, int>> Loud;
			for (auto It = Batteries.begin(); It != Batteries.end();)
			{
				Battery& Of = It->second;
				if (Of.bFires && Now - Of.TellAt > 1.0) // (a stream that ended without a word)
				{
					Of.Streams.clear();
					Of.bFires = false;
					Turn(Of, Now, false);
				}
				while (!Of.Turns.empty() && Now >= Of.Turns.front().first + (Of.Turns.front().second ? 0.0 : Linger))
				{
					const bool bNow = Of.Turns.front().second;
					Of.Turns.erase(Of.Turns.begin());
					if (bNow && !Of.bHeard) Of.Due = Now;
					if (!bNow && Of.bHeard) Hush.push_back(It->first);
					Of.bHeard = bNow;
				}
				if (!Of.bHeard && !Of.bFires && Of.Turns.empty())
				{
					It = Batteries.erase(It);
					continue;
				}
				if (Of.bHeard && Of.Metres < Reach) Loud.push_back({ Of.Metres, It->first });
				++It;
			}
			std::sort(Loud.begin(), Loud.end());
			for (size_t K = 0; K < Loud.size() && static_cast<int>(K) < Most; ++K)
			{
				Battery& Of = Batteries[Loud[K].second];
				if (Now < Of.Due || (!Of.Turns.empty() && Now >= Of.Turns.front().first)) continue; // (it may have just stopped: Linger)
				const Kind* One = KindFor(Of.Slot, Of.Mv);
				const std::string Take = One ? Dice.Pick(One->Takes, Of.Metres) : std::string();
				if (Take.empty())
				{
					Of.Due = Now + 1.0;
					continue;
				}
				const auto Part = Parts.find(Take);
				Of.Due = Now + std::max(0.3, Part == Parts.end() ? 2.0 : Part->second);
				Cue Out;
				Out.Battery = Loud[K].second;
				Out.Take = Take;
				const std::vector<std::string>& Far = One->Takes.Far;
				Out.Db = (std::find(Far.begin(), Far.end(), Take) != Far.end() ? One->FarDb : One->Takes.Db) - std::min(Softest, Softer * static_cast<double>(K));
				Out.X = Of.X;
				Out.Y = Of.Y;
				Out.Z = Of.Z;
				Play.push_back(std::move(Out));
			}
		}

		void Clear() { Batteries.clear(); }

	private:
		struct Kind
		{
			DeepSound::Choice Takes;
			double FarDb = 0.0;
		};

		struct Battery
		{
			int Slot = 1;
			double Mv = 0.0, X = 0.0, Y = 0.0, Z = 0.0, Metres = 0.0, Late = 0.0, TellAt = 0.0, Due = 0.0;
			std::set<int> Streams;
			/** When what it began and ended is heard, in turn (true: it fires). */
			std::vector<std::pair<double, bool>> Turns;
			bool bFires = false, bHeard = false;
		};

		static constexpr double Linger = 0.2;
		double SlowUnder = 870.0, Reach = 4500.0, Softer = 1.5, Softest = 6.0;
		int Most = 10;
		mutable signed char Held[2] = { -1, -1 }; // whether a slot's takes are there (-1: not asked yet)
		std::map<std::string, Kind> Kinds;
		std::map<std::string, double> Parts;
		std::map<int, Battery> Batteries;

		/** A 20 mm by its rounds' speed (every navy's 830 to 840 metres a second; the 25 mm it shares a slot with, 900). Not by
		 * the rate a stream tells: that is all its mount's barrels at once, and more where it stands for several mounts. */
		const Kind* KindFor(int Slot, double Mv) const
		{
			const bool bTwenty = Mv < SlowUnder;
			auto At = Kinds.find(Slot == 2 ? "aa40" : bTwenty ? "aa20" : "aa25");
			if (At == Kinds.end() && Slot != 2) At = Kinds.find(bTwenty ? "aa25" : "aa20");
			return At == Kinds.end() ? nullptr : &At->second;
		}

		/** It begins or ends now, heard its way over the water later; one handed over within Linger never ended. */
		static void Turn(Battery& Of, double Now, bool bFires)
		{
			double At = Now + Of.Late;
			if (!Of.Turns.empty())
			{
				At = std::max(At, Of.Turns.back().first);
				if (bFires && !Of.Turns.back().second && At - Of.Turns.back().first < Linger)
				{
					Of.Turns.pop_back();
					return;
				}
			}
			Of.Turns.push_back({ At, bFires });
		}
	};
}
