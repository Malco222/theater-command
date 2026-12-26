#pragma once

// What is heard under the sea (row "undersound", -TheaterUnderSound): real recordings in place of the made tones the view
// under the water began with. Water carries a low sound far and swallows a high one, so a depth charge close by cracks and
// shakes, and one far off is a deep thump; and it carries every sound at 1,500 metres a second, more than four times as
// fast as air. This part only says which recording is heard, how loud and how late; FSeaUnder::Hear plays it. No engine in
// here: Tools/sea_show/under_sound_test.cpp listens to whole nights with it.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace UnderSound
{
	/** One recording to be heard: its name in /Game/Campaign/Sounds/Real, how loud (1: as recorded), how high, and in how many seconds. */
	struct Heard
	{
		const char* Take = nullptr;
		double Gain = 1.0, Pitch = 1.0, Wait = 0.0;
		explicit operator bool() const { return Take != nullptr; }
	};

	/** Metres a second, in sea water. */
	inline constexpr double Way = 1500.0;
	/** A charge is close by up to CloseBy metres, off to one side up to MidBy, a far thump up to HeardBy. */
	inline constexpr double CloseBy = 80.0, MidBy = 220.0, HeardBy = 1200.0;
	/** A torpedo that strikes a ship this near is one great blow; farther off it is heard as a charge is. */
	inline constexpr double StruckBy = 300.0;
	/** A ship's screws: thrashing within ScrewsClose metres, at their loudest within ScrewsOver, a beat in the water out to ScrewsFar. */
	inline constexpr double ScrewsOver = 30.0, ScrewsClose = 500.0, ScrewsFar = 1600.0;
	/** A running torpedo is heard within FishBy metres, and a tube that fires within TubeBy. */
	inline constexpr double FishBy = 450.0, TubeBy = 400.0;

	/** Quieter by 12 dB for each ten times as far, from From metres on. */
	inline double Falls(double Far, double From) { return std::pow(10.0, -0.6 * std::log10(std::max(Far, From) / From)); }

	class Ears
	{
	public:
		/** At most this many blows begin within Crowd seconds: a pattern of fourteen charges is a roll, not a wall. The last few
		 * places are for those close by, which nobody may miss. */
		static constexpr int MostBlows = 8, MostClose = 11;
		static constexpr double Crowd = 3.0;

		void Begin(uint64_t InSeed)
		{
			*this = Ears();
			Seed = InSeed * 0x9E3779B97F4A7C15ull + 1u;
		}

		/** A charge bursts Far metres from the ear, at Now seconds of the battle. */
		Heard Charge(double Now, double Far)
		{
			static const char* const Mid[] = { "under_charge_mid_01", "under_charge_mid_02", "under_charge_mid_03", "under_charge_mid_04" };
			static const char* const Off[] = { "under_charge_far_01", "under_charge_far_02", "under_charge_far_03" };
			Heard H;
			if (Far > HeardBy || !Room(Now, Far <= CloseBy ? MostClose : MostBlows)) return H;
			if (Far <= CloseBy) { H.Take = Near(); H.Gain = Falls(Far, 30.0); }
			else if (Far <= MidBy) { H.Take = Mid[Another(4, LastMid)]; H.Gain = Falls(Far, CloseBy); }
			else { H.Take = Off[Another(3, LastOff)]; H.Gain = Falls(Far, MidBy); }
			H.Pitch = 0.94 + 0.12 * Chance();
			H.Wait = Far / Way;
			Deafen(Now + H.Wait, (Far <= CloseBy ? 12.0 : Far <= MidBy ? 6.0 : 2.0) * H.Gain);
			return H;
		}

		/** A torpedo strikes a ship: a heavier blow than a charge, so deeper, and at its full weight three times as far off. */
		Heard Struck(double Now, double Far)
		{
			if (Far > StruckBy) return Charge(Now, Far);
			Heard H;
			if (!Room(Now, MostClose)) return H;
			H.Take = Near();
			H.Gain = Falls(Far, 90.0);
			H.Pitch = 0.79 + 0.1 * Chance();
			H.Wait = Far / Way;
			Deafen(Now + H.Wait, 12.0 * H.Gain);
			return H;
		}

		/** What the blows leave of the steady sounds: the ear is stunned for a moment, and they come back within three seconds. */
		double Hears(double Now) const { return std::pow(10.0, -Stunned(Now) / 20.0); }

		/** A charge falls into the sea over the ear. The show lets a whole pattern go in at once: its splashes are heard as a
		 * patter, one after another, for as long as SplashLong seconds; what comes after that is lost in it. */
		static constexpr double SplashApart = 0.13, SplashLong = 1.6;
		Heard Splash(double Now, double Far)
		{
			Heard H;
			if (NextSplash > Now + SplashLong + 1.0) NextSplash = Now; // (a battle wound back)
			const double At = std::max(Now, NextSplash);
			if (At > Now + SplashLong) return H;
			NextSplash = At + SplashApart * (0.7 + 0.8 * Chance());
			H.Take = "under_dip";
			H.Gain = 0.5 * Falls(Far, 20.0);
			H.Pitch = 0.82 + 0.2 * Chance();
			H.Wait = Far / Way + At - Now;
			return H;
		}

		/** An escort's sonar on the hull: Gain as the view's director has it. */
		Heard Ping(double Gain)
		{
			static const char* const Takes[] = { "under_ping_01", "under_ping_02", "under_ping_03", "under_ping_04" };
			Heard H;
			H.Take = Takes[Another(4, LastPing)];
			H.Gain = Gain;
			return H;
		}

		/** The hull gives under the sea's weight, or after a blow. */
		Heard Hull(double Gain)
		{
			static const char* const Takes[] = { "under_hull_1a", "under_hull_1b", "under_hull_2a", "under_hull_2b" };
			Heard H;
			H.Take = Takes[Another(4, LastHull)];
			H.Gain = Gain;
			H.Pitch = 0.92 + 0.16 * Chance();
			return H;
		}

		/** A torpedo leaves a tube of Boat's, at Now seconds of the battle. The show lets a salvo go all at once: its torpedoes are
		 * heard Apart seconds after each other, as the film lets them go (SeaUnderFilm::Apart); with 0 one is heard for them all. */
		Heard Tube(double Now, int Boat, double Far, double Apart)
		{
			Heard H;
			if (Far > TubeBy) return H;
			const bool bSame = Boat == SalvoBy && Now - SalvoAt < 3.0;
			SalvoNth = bSame ? SalvoNth + 1 : 0;
			if (!bSame) { SalvoBy = Boat; SalvoAt = Now; }
			if (SalvoNth >= (Apart > 0.0 ? 6 : 1)) return H;
			H.Take = "under_tube";
			H.Gain = Falls(Far, 40.0) * (SalvoNth ? 0.8 : 1.0);
			H.Pitch = 1.0 - 0.02 * (SalvoNth % 3);
			H.Wait = Far / Way + std::max(0.0, SalvoAt + SalvoNth * Apart - Now);
			return H;
		}

	private:
		uint64_t Seed = 1;
		int LastClose = -1, LastMid = -1, LastOff = -1, LastPing = -1, LastHull = -1;
		int SalvoBy = -1, SalvoNth = 0;
		double SalvoAt = -1e9, NextSplash = -1e9, DeafAt = -1e9, DeafBy = 0.0;
		std::vector<double> Blows;

		double Chance()
		{
			Seed ^= Seed << 13;
			Seed ^= Seed >> 7;
			Seed ^= Seed << 17;
			return static_cast<double>(Seed >> 11) / 9007199254740992.0;
		}
		/** One of Many, never the last one again. */
		int Another(int Many, int& Last)
		{
			int Pick = std::min(Many - 1, static_cast<int>(Chance() * Many));
			if (Pick == Last) Pick = (Pick + 1) % Many;
			return Last = Pick;
		}
		const char* Near()
		{
			static const char* const Close[] = { "under_charge_near_01", "under_charge_near_02", "under_charge_near_03", "under_charge_near_04" };
			return Close[Another(4, LastClose)];
		}
		/** By how many dB the steady sounds are down at Now, after the blow that stuns the most. */
		double Stunned(double Now) const
		{
			const double Age = Now - DeafAt;
			if (Age < 0.0 || Age > 3.0) return 0.0;
			return DeafBy * (Age < 0.9 ? 1.0 - 0.3 * Age / 0.9 : 0.7 * (3.0 - Age) / 2.1);
		}
		void Deafen(double At, double By)
		{
			if (By < Stunned(At)) return;
			DeafAt = At;
			DeafBy = By;
		}
		bool Room(double Now, int Most)
		{
			Blows.erase(std::remove_if(Blows.begin(), Blows.end(), [Now](double T) { return T > Now || Now - T >= Crowd; }), Blows.end());
			if (static_cast<int>(Blows.size()) >= Most) return false;
			Blows.push_back(Now);
			return true;
		}
	};

	/** How loud the two sounds of a ship's screws are, Far metres off at Speed metres a second, and how fast they beat. */
	struct Screws
	{
		double Close = 0.0, Off = 0.0, Pitch = 1.0;
	};
	inline double Ease(double From, double To, double X)
	{
		const double U = std::clamp((X - From) / (To - From), 0.0, 1.0);
		return U * U * (3.0 - 2.0 * U);
	}
	inline Screws ScrewsOf(double Far, double Speed)
	{
		Screws S;
		const double Runs = std::clamp(Speed / 8.0, 0.0, 1.0);
		// (a ship that runs right over the ear swells up, thrashes and is gone, as she does in the recording's own passes)
		S.Close = Runs * std::min(1.0, std::pow(ScrewsOver / std::max(Far, 1.0), 1.1)) * (1.0 - Ease(0.5 * ScrewsClose, ScrewsClose, Far));
		S.Off = 0.45 * Runs * (1.0 - Ease(ScrewsClose, ScrewsFar, Far));
		S.Pitch = 0.82 + 0.36 * std::clamp(Speed / 14.0, 0.0, 1.0);
		return S;
	}
	/** How loud a running torpedo is: never so loud that its hit has nothing left to say. */
	inline double FishAt(double Far) { return 0.65 * (1.0 - Ease(20.0, FishBy, Far)); }

	/** What runs through the water now, as it is heard: it follows what is there within Follows seconds, so a ship that comes
	 * out of nothing, or a torpedo that leaves its tube beside the eye, swells and never clicks. */
	struct Running
	{
		static constexpr double Follows = 0.25;
		Screws Ship;
		double Fish = 0.0;
		void Step(const Screws& Aim, double FishAim, double Seconds)
		{
			const double By = 1.0 - std::exp(-std::clamp(Seconds, 0.0, 1.0) / Follows);
			Ship.Close += (Aim.Close - Ship.Close) * By;
			Ship.Off += (Aim.Off - Ship.Off) * By;
			Ship.Pitch += (Aim.Pitch - Ship.Pitch) * By;
			Fish += (FishAim - Fish) * By;
		}
	};
}
