#pragma once

#include "Battle/DeepSound.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

/**
 * A ship's alarm (the ship list's row "shipalarm", -TheaterShipAlarm; Brian, 25 December 2026: "Should a ship start
 * playing siren when hit?"), decided in plain C++ so that the cloud test (Tools/ship_alarm) hears what the game hears.
 *
 * Once as the fight opens, the ship nearest the ear, a merchant too, calls her men to battle stations. After a torpedo or a blow that is
 * heavy for a ship of her class, the ship that was struck sounds hers for some seconds, and it dies away under her men
 * shouting. A small hit sets off nothing, a ship that blows up has no one left to sound one, no two ships sound one over
 * the other, and none is begun out of hearing. What is sounded stands in Content/Data/Sound/mix-alarm.json, laid
 * over the mix when the row is on: real recordings only, and nothing here makes a sound, it only says which and when.
 *
 * And a sound of its own for each danger ("I was thinking different alert sounds", the same night; he picked "Add all six
 * new sounds"): the enemy's aircraft coming, a submarine found, a torpedo running at her, a fire that has taken hold, the
 * order to abandon ship, and the hull groaning as she goes down. The same sound means the same danger on every ship of
 * every nation, the player's or not. One alarm at a time: a torpedo's cuts any other short, the rest wait their turn or
 * are let go. The groan is no alarm and lies under whatever sounds.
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

	/** What one navy's ships sound to battle stations and after a heavy blow, and the shouts over each, in its own tongue. */
	struct Navy
	{
		DeepSound::Choice Stations, Hit;
		std::vector<Shout> StationsShouts, HitShouts;
	};

	constexpr double Never = 1e18;

	/** One ship as the scene has her this frame: Metres from the ear; bUp while she can sound anything. And what threatens
	 * her: metres to the nearest of the enemy's aircraft; the seconds until one of the enemy's torpedoes strikes her or
	 * passes close by (RunsAtHer), and the same of one that leaves next to no track; whether a fire has hold of her;
	 * whether she is going down, and how far (0 as she starts, 1 under). */
	struct Ship
	{
		int Key = 0;
		std::string Nation, Class;
		double Metres = 0.0;
		bool bUp = true;
		double Planes = Never, Torpedo = Never, FaintTorpedo = Never;
		bool bFire = false, bSinking = false;
		double Down = 0.0;
	};

	/** A thing on the water, in metres and metres a second, any two axes. */
	struct Mover
	{
		double X = 0.0, Y = 0.0, VX = 0.0, VY = 0.0;
	};

	/** Seconds until a torpedo is at its nearest to a ship of a length, both holding their course, if that is within half
	 * her length and Clear metres more of her middle: what a lookout sees, who cannot tell a hit from a near miss. Never,
	 * if it passes wide or is past her. */
	inline double RunsAtHer(const Mover& Torpedo, const Mover& Her, double Long, double Clear)
	{
		const double X = Torpedo.X - Her.X, Y = Torpedo.Y - Her.Y, VX = Torpedo.VX - Her.VX, VY = Torpedo.VY - Her.VY;
		const double Fast = VX * VX + VY * VY;
		if (Fast < 1.0) return Never;
		const double T = -(X * VX + Y * VY) / Fast;
		return T >= 0.0 && std::hypot(X + VX * T, Y + VY * T) <= Long * 0.5 + Clear ? T : Never;
	}

	/** The sound of one danger. Sounded by the nearest ship in it, no farther from the ear than Within; it rings Rings
	 * seconds; the same ship not again within Again, no ship within Apart, and not until Quiet seconds after another alarm
	 * has ended. After: how long the danger must have lasted. */
	struct Alert
	{
		std::string Kind;
		DeepSound::Choice Of;
		std::vector<Shout> Shouts;
		std::vector<std::string> Without; // (classes that sound none)
		double Within = 900.0, Rings = 8.0, Again = 120.0, Apart = 45.0, Quiet = 8.0, After = 0.0;
		/** planes: metres; torpedo: seconds, and those of one with next to no track; submarine: how long a find waits for
		 * its turn, seconds; hull: how far down she is, or After seconds since she began. */
		double Near = 3500.0, Seconds = 25.0, Faint = 8.0, Waits = 12.0, Down = 0.4;
		bool bCuts = false; // (it cuts any other alarm short)
		double LastAt = -Never;
		std::map<int, double> LastOf;
	};

	/** One take to begin now, on a ship. */
	struct Cue
	{
		int Ship = 0;
		std::string Take, Family;
		double Db = 0.0, Along = 0.0;
		bool bAlarm = false;
		bool bHull = false; // (her steel, no alarm: a Hush leaves it)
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
			const Json& Dangers = Block["alerts"];
			for (size_t K = 0; K < Dangers.Keys.size(); ++K)
			{
				if (Dangers.Keys[K].empty() || Dangers.Keys[K][0] == '_' || !Dangers.Values[K]["on"].Truth(true)) continue;
				const Json& From = Dangers.Values[K];
				Alert Made;
				Made.Kind = Dangers.Keys[K];
				Made.Of = DeepSound::ReadChoice(From);
				if (!Made.Of.Any()) continue;
				Made.Shouts = ShoutsOf(From["shouts"]);
				Made.Without = DeepSound::NamesOf(From["without"]);
				for (const std::pair<const char*, double Alert::*>& Each : { std::pair<const char*, double Alert::*>{ "within", &Alert::Within }, { "rings", &Alert::Rings }, { "again", &Alert::Again },
				     { "apart", &Alert::Apart }, { "quiet", &Alert::Quiet }, { "after", &Alert::After }, { "near", &Alert::Near }, { "seconds", &Alert::Seconds }, { "faint", &Alert::Faint },
				     { "waits", &Alert::Waits }, { "down", &Alert::Down } })
					Made.*Each.second = std::max(0.0, From[Each.first].Num(Made.*Each.second));
				Made.bCuts = From["cuts"].Truth(false);
				Made.Of.After = 0.0; // (After is the danger's here, not the take's)
				// (over the ships an air battle attacks the raid's own alarm is the call to battle stations)
				if (bAir && Made.Kind == "planes") bStations = false;
				Alerts.push_back(std::move(Made));
			}
			bOn = !Navies.empty() || !Alerts.empty();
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
			for (const Alert& One : Alerts)
			{
				DeepSound::NamesInto(One.Of, Out);
				for (const Shout& Each : One.Shouts) DeepSound::NamesInto(Each.Of, Out);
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

		/** Her sonar has found a submarine. */
		void Found(int Key, double Now)
		{
			if (bOn && Has("submarine")) Finds[Key] = Now;
		}

		/** She blew up, or broke in two: whatever she was to sound, or is sounding, ends, and no one is left to sound more. */
		void Lost(int Key)
		{
			if (!bOn) return;
			Gone.insert(Key);
			Blows.erase(std::remove_if(Blows.begin(), Blows.end(), [Key](const Blow& B) { return B.Ship == Key; }), Blows.end());
			if (RingsOn == Key) bCutShort = true;
		}

		/** Whether anything is due, or sounding: then every frame counts. */
		bool Busy() const { return bOn && (bStations || !Blows.empty() || !Held.empty() || RingsOn != None); }

		/** Whether this frame has anything to look at: without it the scene need not list its ships. While nothing is due
		 * the dangers are looked for five times a second. */
		bool Looks(double Now) const { return Busy() || (bOn && !Alerts.empty() && Now - LookedAt >= 0.2); }

		/** Whether a danger has a sound in the mix: the scene need not work out what no one will sound. */
		bool Has(const std::string& Kind) const
		{
			for (const Alert& One : Alerts)
				if (One.Kind == Kind) return true;
			return false;
		}

		/** One frame: the takes to begin now into Play, and the ships whose alarm is to stop short into Hush. */
		void Frame(double Now, const std::vector<Ship>& Ships, std::vector<Cue>& Play, std::vector<int>& Hush)
		{
			if (!Looks(Now)) return;
			LookedAt = Now;
			if (OpenAt < 0.0) OpenAt = Now;
			for (const Ship& One : Ships)
			{
				if (One.bFire) FireSince.emplace(One.Key, Now);
				else FireSince.erase(One.Key);
				if (One.bSinking) SinkSince.emplace(One.Key, Now);
			}
			if (RingsOn != None)
			{
				const Ship* On = Find(Ships, RingsOn);
				if (bCutShort || !On || !On->bUp) Silence(Hush, Now);
				else if (Now >= RingsTill && Held.empty())
				{
					RingsOn = None;
					QuietFrom = Now;
				}
			}
			if (bStations && Now - OpenAt > StationsAfter + StationsBy) bStations = false;
			if (bStations && RingsOn == None && Now - OpenAt >= StationsAfter)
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
			// (nor does one ship's hit cut short another's warning of a torpedo)
			if (Next && Now - LastHitAt >= Apart && !(RingsOn != None && bRingCuts && RingsOn != Next->Key))
			{
				if (RingsOn != None) Silence(Hush, Now);
				LastHitAt = Now;
				LastOf[Next->Key] = Now;
				Begin(*Next, Now, true);
			}
			Warn(Ships, Now, Play, Hush);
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

		std::vector<Alert> Alerts; // (the first the most urgent)
		std::vector<Blow> Blows;
		std::vector<Waiting> Held;
		std::map<int, double> LastOf, Finds, FireSince, SinkSince;
		std::set<int> Gone;
		double OpenAt = -1.0, LastHitAt = -1e9, RingsTill = 0.0, QuietFrom = -Never, LookedAt = -Never;
		int RingsOn = None;
		bool bCutShort = false, bRingCuts = false;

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
			return !Gone.count(One.Key) && std::find(Without.begin(), Without.end(), One.Class) == Without.end() && NavyFor(One.Nation);
		}

		static double Since(const std::map<int, double>& Of, int Key, double Now)
		{
			const auto At = Of.find(Key);
			return At == Of.end() ? -1.0 : Now - At->second;
		}

		/** Whether a ship is in the danger an alert tells of, and can tell of it. */
		bool InDanger(const Alert& A, const Ship& S, double Now) const
		{
			if (std::find(A.Without.begin(), A.Without.end(), S.Class) != A.Without.end()) return false;
			if (A.Kind == "hull") return S.bSinking && S.Down < 0.9 && (S.Down >= A.Down || Since(SinkSince, S.Key, Now) >= A.After);
			if (!S.bUp || Gone.count(S.Key)) return false;
			if (A.Kind == "abandon") return S.bSinking && Since(SinkSince, S.Key, Now) >= A.After;
			if (S.bSinking) return false;
			if (A.Kind == "planes") return S.Planes <= A.Near;
			if (A.Kind == "torpedo") return S.Torpedo <= A.Seconds || S.FaintTorpedo <= A.Faint;
			if (A.Kind == "submarine") return Finds.count(S.Key) != 0;
			return A.Kind == "fire" && S.bFire && Since(FireSince, S.Key, Now) >= A.After;
		}

		/** The dangers, the most urgent first: at most one alarm begun a frame, and a groan. */
		void Warn(const std::vector<Ship>& Ships, double Now, std::vector<Cue>& Play, std::vector<int>& Hush)
		{
			bool bBegan = false;
			for (Alert& A : Alerts)
			{
				const bool bHull = A.Kind == "hull";
				if (A.Kind == "submarine")
					for (auto At = Finds.begin(); At != Finds.end();) At = Now - At->second > A.Waits ? Finds.erase(At) : std::next(At);
				if (Now - A.LastAt < A.Apart) continue;
				if (!bHull && !A.bCuts && bStations && Now - OpenAt < StationsAfter + 1.0) continue; // (the call to battle stations first)
				if (!bHull && (bBegan || (RingsOn != None ? !A.bCuts || bRingCuts : Now - QuietFrom < A.Quiet))) continue;
				const Ship* On = nullptr;
				for (const Ship& One : Ships)
				{
					if (One.Metres > A.Within || (On && One.Metres >= On->Metres) || !InDanger(A, One, Now)) continue;
					const auto Last = A.LastOf.find(One.Key);
					if (Last == A.LastOf.end() || Now - Last->second >= A.Again) On = &One;
				}
				const std::string Take = On ? Dice.Pick(A.Of, On->Metres) : std::string();
				if (Take.empty()) continue;
				A.LastAt = A.LastOf[On->Key] = Now;
				if (bHull)
				{
					// (begun at once and never held: it is no part of any alarm)
					Play.push_back(CueOf(On->Key, A.Of, Take, AlarmFamily, 0.0, false));
					Play.back().bHull = true;
					continue;
				}
				if (RingsOn != None) Silence(Hush, Now);
				bBegan = true;
				bStations = false;
				if (A.Kind == "submarine") Finds.clear();
				Hold(On->Key, Now, A.Of, Take, AlarmFamily, 0.0, true);
				for (const Shout& Each : A.Shouts)
				{
					const std::string Said = Dice.Pick(Each.Of, On->Metres);
					if (!Said.empty()) Hold(On->Key, Now + Each.At, Each.Of, Said, VoiceFamily, Each.Along, false);
				}
				RingsOn = On->Key;
				RingsTill = Now + A.Rings;
				bRingCuts = A.bCuts;
			}
		}

		const Ship* Nearest(const std::vector<Ship>& Ships, double Within) const
		{
			const Ship* Out = nullptr;
			for (const Ship& One : Ships)
				if (One.bUp && One.Metres <= Within && (!Out || One.Metres < Out->Metres) && Sounds(One)) Out = &One;
			return Out;
		}

		void Silence(std::vector<int>& Hush, double Now)
		{
			Hush.push_back(RingsOn);
			RingsOn = None;
			QuietFrom = Now;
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
			bRingCuts = false;
		}

		static Cue CueOf(int Key, const DeepSound::Choice& Of, const std::string& Take, const std::string& Family, double Along, bool bAlarm)
		{
			Cue Out;
			Out.Ship = Key;
			Out.Take = Take;
			Out.Family = Of.Family.empty() ? Family : Of.Family;
			Out.Db = Of.Db;
			Out.Along = Along;
			Out.bAlarm = bAlarm;
			return Out;
		}

		void Hold(int Key, double Due, const DeepSound::Choice& Of, const std::string& Take, const std::string& Family, double Along, bool bAlarm)
		{
			Held.push_back({ Due, CueOf(Key, Of, Take, Family, Along, bAlarm) });
		}
	};
}
