#pragma once

#include "Battle/DeepSound.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <string>
#include <vector>

/**
 * A warship's alarm (the ship list's row "shipalarm", -TheaterShipAlarm; Brian, 25 December 2026: "Should a ship start
 * playing siren when hit?"), decided in plain C++ so that the cloud test (Tools/ship_alarm) hears what the game hears.
 *
 * Once as the fight opens, the warship nearest the ear calls her men to battle stations. After a torpedo or a blow that is
 * heavy for a ship of her class, the ship that was struck sounds hers for some seconds, and it dies away under her men
 * shouting. A small hit sets off nothing, a ship that blows up has no one left to sound one, no two ships sound one over
 * the other, and none is begun out of hearing. What each navy sounds stands in Content/Data/Sound/mix-alarm.json, laid
 * over the mix when the row is on: real recordings only, and nothing here makes a sound, it only says which and when.
 *
 * With the row off none of this is reached: Watch::bOn stays false. Its dice are its own, never the battle's. Its clock is
 * the listener's own seconds, not the battle's.
 */
namespace ShipAlarm
{
	using LandJson::Json;

	/** Whether a blow is heavy for the ship it strikes: a torpedo on any; a shell by its calibre (millimetres) and a bomb by
	 * its weight (kilograms), the lighter ones too on a destroyer or a merchant, and a lighter bomb on a carrier, whose deck
	 * and aircraft it reaches. Size 0 (not known) is not. */
	inline bool HeavyBlow(const std::string& Kind, double Size, const std::string& Class)
	{
		if (Kind == "torpedo") return true;
		const bool bSmallShip = Class != "bb" && Class != "ag" && Class != "cv" && Class != "ca" && Class != "cl";
		if (Kind == "shell") return Size >= (bSmallShip ? 150.0 : 280.0);
		return Kind == "bomb" && Size >= (bSmallShip || Class == "cv" ? 200.0 : 400.0);
	}

	/** A shout: one of its takes, At seconds after the alarm it follows has begun, Along her from amidships (metres). */
	struct Shout
	{
		double At = 0.0, Along = 0.0;
		DeepSound::Choice Of;
	};

	/** What one navy's ships sound: to battle stations and after a heavy blow, and the shouts over each. */
	struct Navy
	{
		DeepSound::Choice Stations, Hit;
		std::vector<Shout> StationsShouts, HitShouts;
	};

	/** One ship as the scene has her this frame: Metres from the ear; bUp while she can sound anything. */
	struct Ship
	{
		int Key = 0;
		std::string Nation, Class;
		double Metres = 0.0;
		bool bUp = true;
	};

	/** One take to begin now, on a ship. */
	struct Cue
	{
		int Ship = 0;
		std::string Take, Family;
		double Db = 0.0, Along = 0.0;
		bool bAlarm = false;
	};

	class Watch
	{
	public:
		bool bOn = false;
		DeepSound::Picker Dice;

		/** The mix's "shipAlarm" block; bOn once there is one with a navy in it. bAir: an air battle's ships, whose fight
		 * opens as the aircraft come near them, however long that takes. */
		void Read(const Json& Block, bool bAir)
		{
			*this = Watch();
			if (!Block.IsObject()) return;
			const Json& Call = Block["stations"];
			bStations = Call["on"].Truth(true);
			StationsAfter = std::max(0.0, Call["after"].Num(StationsAfter));
			StationsBy = bAir ? 1e9 : std::max(0.0, Call["by"].Num(StationsBy));
			StationsWithin = std::max(0.0, Call["within"].Num(StationsWithin));
			StationsRing = std::max(0.0, Call["rings"].Num(StationsRing));
			const Json& After = Block["hit"];
			HitAfter = std::max(0.0, After["after"].Num(HitAfter));
			HitWithin = std::max(0.0, After["within"].Num(HitWithin));
			HitRing = std::max(0.0, After["rings"].Num(HitRing));
			Again = std::max(0.0, After["again"].Num(Again));
			Apart = std::max(0.0, After["apart"].Num(Apart));
			AlarmFamily = Block["family"].Str(AlarmFamily.c_str());
			VoiceFamily = Block["voices"].Str(VoiceFamily.c_str());
			for (const std::string& Name : DeepSound::NamesOf(Block["without"])) Without.push_back(Name);
			const Json& Fleets = Block["navies"];
			for (size_t K = 0; K < Fleets.Keys.size(); ++K)
			{
				if (Fleets.Keys[K].empty() || Fleets.Keys[K][0] == '_') continue;
				const Json& From = Fleets.Values[K];
				Navy Made;
				Made.Stations = DeepSound::ReadChoice(From["stations"]);
				Made.Hit = DeepSound::ReadChoice(From["hit"]);
				Made.StationsShouts = ShoutsOf(From["stationsShouts"]);
				Made.HitShouts = ShoutsOf(From["hitShouts"]);
				Navies[Fleets.Keys[K]] = std::move(Made);
			}
			const Json& Whose = Block["of"];
			for (size_t K = 0; K < Whose.Keys.size(); ++K) NavyOf[Upper(Whose.Keys[K])] = Whose.Values[K].Str("");
			OtherNavy = Block["others"].Str("");
			bOn = !Navies.empty();
		}

		/** Every take named, once each: fetched as the battle opens, so that none is in the fight. */
		std::vector<std::string> Names() const
		{
			std::vector<std::string> Out;
			for (const std::pair<const std::string, Navy>& One : Navies)
			{
				DeepSound::NamesInto(One.second.Stations, Out);
				DeepSound::NamesInto(One.second.Hit, Out);
				for (const std::vector<Shout>* List : { &One.second.StationsShouts, &One.second.HitShouts })
					for (const Shout& Each : *List) DeepSound::NamesInto(Each.Of, Out);
			}
			std::sort(Out.begin(), Out.end());
			Out.erase(std::unique(Out.begin(), Out.end()), Out.end());
			return Out;
		}

		/** What a ship of a nation sounds; null for a nation with nothing and no other to stand in for it. */
		const Navy* NavyFor(const std::string& Nation) const
		{
			const auto Found = NavyOf.find(Upper(Nation));
			const auto Out = Navies.find(Found != NavyOf.end() ? Found->second : OtherNavy);
			return Out != Navies.end() ? &Out->second : nullptr;
		}

		/** A blow on a ship at Now. Any blow ends the time for a call to battle stations: the fight is past its opening. */
		void Struck(int Key, bool bHeavy, double Now)
		{
			if (!bOn) return;
			bStations = false;
			if (!bHeavy) return;
			for (const Blow& Each : Blows)
				if (Each.Ship == Key) return;
			const auto Last = LastOf.find(Key);
			if (Last != LastOf.end() && Now - Last->second < Again) return;
			Blows.push_back({ Key, Now + HitAfter });
		}

		/** She blew up, or broke in two: whatever she was to sound, or is sounding, ends. */
		void Lost(int Key)
		{
			if (!bOn) return;
			Blows.erase(std::remove_if(Blows.begin(), Blows.end(), [Key](const Blow& B) { return B.Ship == Key; }), Blows.end());
			if (RingsOn == Key) bCutShort = true;
			LastOf[Key] = 1e18; // (never again)
		}

		/** Whether Frame has anything to look at: without it the scene need not list its ships. */
		bool Busy() const { return bOn && (bStations || !Blows.empty() || !Held.empty() || RingsOn != None); }

		/** One frame: the takes to begin now into Play, and the ships whose alarm is to stop short into Hush. */
		void Frame(double Now, const std::vector<Ship>& Ships, std::vector<Cue>& Play, std::vector<int>& Hush)
		{
			if (!Busy()) return;
			if (OpenAt < 0.0) OpenAt = Now;
			if (RingsOn != None)
			{
				const Ship* On = Find(Ships, RingsOn);
				if (bCutShort || !On || !On->bUp) Silence(Hush);
				else if (Now >= RingsTill && Held.empty()) RingsOn = None;
			}
			if (bStations && Now - OpenAt > StationsAfter + StationsBy) bStations = false;
			if (bStations && Now - OpenAt >= StationsAfter)
				if (const Ship* Near = Nearest(Ships, StationsWithin))
				{
					bStations = false;
					Begin(*Near, Now, false);
				}
			// (of blows due together the nearest is heard; one out of hearing, or while another ship's still rings, is let go)
			const Ship* Next = nullptr;
			for (size_t K = 0; K < Blows.size();)
			{
				if (Now < Blows[K].Due)
				{
					++K;
					continue;
				}
				const Ship* Hurt = Find(Ships, Blows[K].Ship);
				if (Hurt && Hurt->bUp && Sounds(*Hurt) && Hurt->Metres <= HitWithin && (!Next || Hurt->Metres < Next->Metres)) Next = Hurt;
				Blows.erase(Blows.begin() + static_cast<std::ptrdiff_t>(K));
			}
			if (Next && Now - LastHitAt >= Apart)
			{
				if (RingsOn != None) Silence(Hush);
				LastHitAt = Now;
				LastOf[Next->Key] = Now;
				Begin(*Next, Now, true);
			}
			for (size_t K = 0; K < Held.size();)
			{
				if (Now < Held[K].Due)
				{
					++K;
					continue;
				}
				Play.push_back(Held[K].What);
				Held.erase(Held.begin() + static_cast<std::ptrdiff_t>(K));
			}
		}

	private:
		static constexpr int None = -2147483647;
		struct Blow
		{
			int Ship = 0;
			double Due = 0.0;
		};
		struct Waiting
		{
			double Due = 0.0;
			Cue What;
		};

		std::map<std::string, Navy> Navies;
		std::map<std::string, std::string> NavyOf;
		std::string OtherNavy, AlarmFamily = "ships", VoiceFamily = "voices";
		std::vector<std::string> Without; // (classes that sound none: a boat's own klaxon is her dive's)
		bool bStations = false;
		double StationsAfter = 1.0, StationsBy = 45.0, StationsWithin = 900.0, StationsRing = 9.0;
		double HitAfter = 1.7, HitWithin = 1200.0, HitRing = 6.0, Again = 45.0, Apart = 14.0;

		std::vector<Blow> Blows;
		std::vector<Waiting> Held;
		std::map<int, double> LastOf;
		double OpenAt = -1.0, LastHitAt = -1e9, RingsTill = 0.0;
		int RingsOn = None;
		bool bCutShort = false;

		static std::string Upper(const std::string& Text)
		{
			std::string Out;
			for (const char C : Text) Out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(C))));
			return Out;
		}

		static std::vector<Shout> ShoutsOf(const Json& List)
		{
			std::vector<Shout> Out;
			for (const Json& One : List.Items)
			{
				Shout Made;
				Made.At = std::clamp(One["at"].Num(0.0), 0.0, 60.0);
				Made.Along = std::clamp(One["along"].Num(0.0), -200.0, 200.0);
				Made.Of = DeepSound::ReadChoice(One);
				if (Made.Of.Any()) Out.push_back(std::move(Made));
			}
			return Out;
		}

		static const Ship* Find(const std::vector<Ship>& Ships, int Key)
		{
			for (const Ship& One : Ships)
				if (One.Key == Key) return &One;
			return nullptr;
		}

		bool Sounds(const Ship& One) const
		{
			return std::find(Without.begin(), Without.end(), One.Class) == Without.end() && NavyFor(One.Nation);
		}

		const Ship* Nearest(const std::vector<Ship>& Ships, double Within) const
		{
			const Ship* Out = nullptr;
			for (const Ship& One : Ships)
				if (One.bUp && One.Metres <= Within && (!Out || One.Metres < Out->Metres) && Sounds(One)) Out = &One;
			return Out;
		}

		void Silence(std::vector<int>& Hush)
		{
			Hush.push_back(RingsOn);
			RingsOn = None;
			bCutShort = false;
			Held.clear();
		}

		void Begin(const Ship& On, double Now, bool bHit)
		{
			const Navy* Hers = NavyFor(On.Nation);
			if (!Hers) return;
			const DeepSound::Choice& Alarm = bHit ? Hers->Hit : Hers->Stations;
			const std::string Take = Dice.Pick(Alarm, On.Metres);
			if (Take.empty()) return; // (the game has not got it: no shouting over nothing)
			Hold(On.Key, Now, Alarm, Take, AlarmFamily, 0.0, true);
			for (const Shout& Each : bHit ? Hers->HitShouts : Hers->StationsShouts)
			{
				const std::string Said = Dice.Pick(Each.Of, On.Metres);
				if (!Said.empty()) Hold(On.Key, Now + Each.At, Each.Of, Said, VoiceFamily, Each.Along, false);
			}
			RingsOn = On.Key;
			RingsTill = Now + (bHit ? HitRing : StationsRing);
		}

		void Hold(int Key, double Due, const DeepSound::Choice& Of, const std::string& Take, const std::string& Family, double Along, bool bAlarm)
		{
			Waiting One;
			One.Due = Due;
			One.What.Ship = Key;
			One.What.Take = Take;
			One.What.Family = Of.Family.empty() ? Family : Of.Family;
			One.What.Db = Of.Db;
			One.What.Along = Along;
			One.What.bAlarm = bAlarm;
			Held.push_back(std::move(One));
		}
	};
}
