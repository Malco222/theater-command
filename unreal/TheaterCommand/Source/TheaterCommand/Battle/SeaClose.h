#pragma once

#include "Battle/DeepSound.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

/**
 * The sea and the ships heard from close by (the ship list's row "seaclose", -TheaterSeaClose), decided in plain C++ so that
 * the cloud test (Tools/sea_close) hears what the game hears. What the picture has and nobody heard:
 *
 *  - a wave that strikes a ship's side (HullSea's hits, the row "hullsea"): a heavy blow or a slap, by how hard it struck;
 *  - the water of a shell or a bomb that missed, coming down again (the splash itself is the mix's own, as before), on the
 *    sea and, close beside a ship, on her deck (SeaDeluge);
 *  - an aircraft that goes into the sea;
 *  - the sea pouring into a sinking ship, and closing over her;
 *  - sailors who run to their guns (the row "crewstations"): boots on the deck and on the ladders, and the steel doors they
 *    come out of.
 *
 * Content/Data/Sound/mix-sea-close.json says which recordings and how loud, laid over the mix when the row is on: real
 * recordings only, and nothing here makes a sound, it only says which, when and where. Its dice are its own, never the
 * battle's, and its clock is the listener's own seconds. With the row off none of this is reached: Ears::bOn stays false.
 */
namespace SeaClose
{
	using LandJson::Json;

	/** Metres on the show's ground, Z over the still sea. */
	struct Place
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
	};

	/** A take to begin now. */
	struct Cue
	{
		std::string Take, Family;
		double Db = 0.0;
		Place At;
	};

	/** A wave against a ship's side: how hard (0 to 1), and how far from the ear (metres). */
	struct Blow
	{
		Place At;
		double Strength = 0.0, Metres = 0.0;
	};

	/** A ship that is going down: how far she is (0 as she starts, 1 under). */
	struct Sinking
	{
		int Key = 0;
		double Down = 0.0, Metres = 0.0;
		Place At;
	};

	/** A man on his way to his post, and one of her steel doors: how far open (0 shut, 1 wide). */
	struct Runner
	{
		Place At;
		double Metres = 0.0;
		bool bLadder = false;
	};
	struct Door
	{
		int Key = 0; // (a number of its own among all doors of all ships)
		double Open = 0.0, Metres = 0.0;
		Place At;
	};

	/** One kind of sound: its takes, how near the ear has to be, the least seconds between two, and the most of them in any
	 * five seconds. With "on" false in the file it is silent, and its takes are not asked for. */
	struct Kind
	{
		DeepSound::Choice Of;
		double Within = 300.0, Apart = 1.0;
		int Most = 4;
		std::vector<double> Begun; // (those of the last five seconds)
		double Last = -1e9;

		void Read(const Json& J, double NearerThan, double Gap, int Many)
		{
			Of = J["on"].Truth(true) ? DeepSound::ReadChoice(J) : DeepSound::Choice();
			Within = std::max(0.0, J["within"].Num(NearerThan));
			Apart = std::max(0.0, J["apart"].Num(Gap));
			Most = std::max(1, static_cast<int>(J["most"].Num(Many)));
		}
		bool May(double Now, double Metres)
		{
			Begun.erase(std::remove_if(Begun.begin(), Begun.end(), [Now](double T) { return T < Now - 5.0 || T > Now + 1.0; }), Begun.end());
			return Of.Any() && Metres <= Within && static_cast<int>(Begun.size()) < Most && (Now - Last >= Apart || Now < Last);
		}
		void Began(double Now)
		{
			Begun.push_back(Now);
			Last = Now;
		}
	};

	class Ears
	{
	public:
		bool bOn = false;
		DeepSound::Picker Dice;

		/** The mix's "seaClose" block; on once there is one with a take in it. */
		void Read(const Json& Block)
		{
			*this = Ears();
			if (!Block.IsObject()) return;
			Heavy.Read(Block["hullHeavy"], 260.0, 1.6, 2);
			Light.Read(Block["hullLight"], 160.0, 0.9, 4);
			HeavyFrom = std::clamp(Block["hullHeavy"]["from"].Num(HeavyFrom), 0.05, 1.0);
			SoftDb = std::max(0.0, Block["hullLight"]["soft"].Num(SoftDb));
			FallsHeavy.Read(Block["fallsHeavy"], 1400.0, 0.7, 3);
			FallsLight.Read(Block["fallsLight"], 700.0, 0.7, 3);
			TallFrom = Block["fallsHeavy"]["tall"].Num(TallFrom);
			FallsAfter = std::max(0.0, Block["fallsHeavy"]["comes"].Num(FallsAfter));
			Deck.Read(Block["deck"], 160.0, 0.6, 3);
			Plane.Read(Block["plane"], 2500.0, 0.3, 3);
			Fills.Read(Block["fills"], 700.0, 9.0, 1);
			FillsFrom = std::clamp(Block["fills"]["from"].Num(FillsFrom), 0.0, 1.0);
			Closes.Read(Block["closes"], 900.0, 2.0, 2);
			ClosesAt = std::clamp(Block["closes"]["at"].Num(ClosesAt), 0.0, 1.0);
			Many.Read(Block["bootsMany"], 110.0, 1.9, 3);
			Few.Read(Block["bootsFew"], 60.0, 1.5, 3);
			ManyFrom = std::max(1, static_cast<int>(Block["bootsMany"]["men"].Num(ManyFrom)));
			Ladder.Read(Block["ladder"], 40.0, 1.6, 2);
			Hatch.Read(Block["hatch"], 90.0, 0.35, 4);
			for (const Kind* One : All())
			{
				bOn = bOn || One->Of.Any();
			}
		}

		/** Every take it can ask for, so that the scene has them ready. */
		std::vector<std::string> Names() const
		{
			std::vector<std::string> Out;
			for (const Kind* One : All())
			{
				DeepSound::NamesInto(One->Of, Out);
			}
			return Out;
		}

		/** This frame's waves against the ships' sides: the one that is loudest at the ear is heard, unless another is too
		 * close before it. */
		void Waves(double Now, const std::vector<Blow>& Blows, std::vector<Cue>& Out)
		{
			const Blow* Best = nullptr;
			double Loudest = -1.0;
			for (const Blow& One : Blows)
			{
				const double Loud = One.Strength / std::max(One.Metres, 20.0);
				if (One.Metres <= std::max(Heavy.Within, Light.Within) && Loud > Loudest)
				{
					Loudest = Loud;
					Best = &One;
				}
			}
			if (!Best)
			{
				return;
			}
			const bool bHeavy = Best->Strength >= HeavyFrom && Heavy.May(Now, Best->Metres);
			if (bHeavy)
			{
				Begin(Heavy, Now, Best->At, Best->Metres, 4.0 * (Best->Strength - 1.0) / std::max(1.0 - HeavyFrom, 0.05), Out);
			}
			else if (Light.May(Now, Best->Metres) && (Now - Heavy.Last >= Light.Apart || Now < Heavy.Last))
			{
				Begin(Light, Now, Best->At, Best->Metres, -SoftDb * std::clamp(1.0 - Best->Strength / HeavyFrom, 0.0, 1.0), Out);
			}
		}

		/** A shell or a bomb went into the sea: its column High metres (SeaDeluge::HighOf) comes down again. Fast: how many
		 * times as fast as life the battle runs. */
		void Column(double Now, double High, const Place& At, double Metres, double Fast)
		{
			if (!(High > 0.0) || Held.size() >= HeldMost)
			{
				return;
			}
			Kind& Falls = High >= TallFrom ? FallsHeavy : FallsLight;
			Hold(Falls, Now + (FallsAfter * std::sqrt(High / 40.0) + Travels(Metres)) / std::max(Fast, 0.1), At, Metres);
		}

		/** And comes down on a ship's deck, After of the battle's seconds from now. */
		void Aboard(double Now, double After, const Place& At, double Metres, double Fast)
		{
			if (Held.size() < HeldMost && Metres <= Deck.Within)
			{
				Hold(Deck, Now + After / std::max(Fast, 0.1), At, Metres);
			}
		}

		/** An aircraft went into the sea. */
		void Ditched(double Now, const Place& At, double Metres, double Fast)
		{
			if (Held.size() < HeldMost)
			{
				Hold(Plane, Now + Travels(Metres) / std::max(Fast, 0.1), At, Metres);
			}
		}

		/** The ships that are going down now: the nearest is heard filling, and each once as the sea closes over her. */
		void Sinks(double Now, const std::vector<Sinking>& Ships, std::vector<Cue>& Out)
		{
			const Sinking* Nearest = nullptr;
			for (const Sinking& Ship : Ships)
			{
				double& Was = WasDown.try_emplace(Ship.Key, Ship.Down).first->second;
				if (Was < ClosesAt && Ship.Down >= ClosesAt && Closes.May(Now, Ship.Metres))
				{
					Begin(Closes, Now, Ship.At, Ship.Metres, 0.0, Out);
				}
				Was = Ship.Down;
				if (Ship.Down >= FillsFrom && Ship.Down < ClosesAt - 0.04 && (!Nearest || Ship.Metres < Nearest->Metres))
				{
					Nearest = &Ship;
				}
			}
			if (Nearest && Fills.May(Now, Nearest->Metres))
			{
				Begin(Fills, Now, Nearest->At, Nearest->Metres, 0.0, Out);
			}
		}

		/** Sailors running to their guns, and the doors they come out of. */
		void Boots(double Now, const std::vector<Runner>& Men, const std::vector<Door>& Doors, std::vector<Cue>& Out)
		{
			// (a flung door strikes the steel behind it as it is wide open, and slams as it falls shut)
			for (const Door& One : Doors)
			{
				double& Was = WasOpen.try_emplace(One.Key, One.Open).first->second;
				const bool bFlung = Was < 0.97 && One.Open >= 0.97, bShut = Was > 0.03 && One.Open <= 0.03;
				Was = One.Open;
				if ((bFlung || bShut) && Hatch.May(Now, One.Metres))
				{
					Begin(Hatch, Now, One.At, One.Metres, bShut ? -2.0 : 0.0, Out);
				}
			}
			// (where they are heard from: the middle of those near the ear, the nearest counting most)
			Kind* Feet = nullptr;
			int Near = 0;
			double Weight = 0.0, Least = 1e9;
			Place Middle;
			const Runner* Climbs = nullptr;
			const double Reach = std::max(Many.Within, Few.Within);
			for (const Runner& Man : Men)
			{
				if (Man.Metres > Reach)
				{
					continue;
				}
				if (Man.bLadder)
				{
					if (Man.Metres <= Ladder.Within && (!Climbs || Man.Metres < Climbs->Metres)) Climbs = &Man;
					continue;
				}
				const double W = 1.0 / std::pow(std::max(Man.Metres, 3.0), 2.0);
				++Near;
				Weight += W;
				Middle.X += W * Man.At.X;
				Middle.Y += W * Man.At.Y;
				Middle.Z += W * Man.At.Z;
				Least = std::min(Least, Man.Metres);
			}
			if (Near > 0)
			{
				Middle = { Middle.X / Weight, Middle.Y / Weight, Middle.Z / Weight };
				Feet = Near >= ManyFrom ? &Many : &Few;
				if (Feet->May(Now, Least) && Now - std::max(Many.Last, Few.Last) >= Feet->Apart)
				{
					Begin(*Feet, Now, Middle, Least, 0.0, Out);
				}
			}
			if (Climbs && Ladder.May(Now, Climbs->Metres))
			{
				Begin(Ladder, Now, Climbs->At, Climbs->Metres, 0.0, Out);
			}
		}

		/** What was held until now. */
		void Due(double Now, std::vector<Cue>& Out)
		{
			for (size_t K = 0; K < Held.size();)
			{
				if (Held[K].When > Now)
				{
					++K;
					continue;
				}
				const Later One = Held[K];
				Held.erase(Held.begin() + static_cast<std::ptrdiff_t>(K));
				if (One.Of->May(Now, One.Metres))
				{
					Begin(*One.Of, Now, One.At, One.Metres, 0.0, Out);
				}
			}
		}

		/** Whether the sailors' feet and doors are to be told at all. */
		bool HearsFeet() const { return Many.Of.Any() || Few.Of.Any() || Ladder.Of.Any() || Hatch.Of.Any(); }

		/** The picture jumped: what was held is let go. */
		void Drop() { Held.clear(); }

		/** How many of each were heard, for the log. */
		std::string Line() const
		{
			std::string Out;
			for (const auto& [Take, Times] : Heard)
			{
				Out += (Out.empty() ? "" : ", ") + Take + " " + std::to_string(Times);
			}
			return Out.empty() ? "nothing" : Out;
		}

	private:
		struct Later
		{
			double When = 0.0;
			Kind* Of = nullptr;
			Place At;
			double Metres = 0.0;
		};
		static constexpr size_t HeldMost = 48;

		Kind Heavy, Light, FallsHeavy, FallsLight, Deck, Plane, Fills, Closes, Many, Few, Ladder, Hatch;
		double HeavyFrom = 0.55, SoftDb = 9.0, TallFrom = 36.0, FallsAfter = 1.5, FillsFrom = 0.1, ClosesAt = 0.9;
		int ManyFrom = 4;
		std::vector<Later> Held;
		std::map<int, double> WasDown, WasOpen;
		std::map<std::string, int> Heard;

		std::vector<const Kind*> All() const { return { &Heavy, &Light, &FallsHeavy, &FallsLight, &Deck, &Plane, &Fills, &Closes, &Many, &Few, &Ladder, &Hatch }; }

		/** Sound crosses the water at 343 m a second; what is near is heard as it is seen. */
		static double Travels(double Metres) { return Metres > 150.0 ? std::min(Metres / 343.0, 8.0) : 0.0; }

		void Hold(Kind& Of, double When, const Place& At, double Metres)
		{
			if (Of.Of.Any() && Metres <= Of.Within)
			{
				Held.push_back({ When, &Of, At, Metres });
			}
		}

		void Begin(Kind& Of, double Now, const Place& At, double Metres, double Db, std::vector<Cue>& Out)
		{
			const std::string Take = Dice.Pick(Of.Of, Metres);
			Of.Began(Now);
			if (Take.empty())
			{
				return;
			}
			++Heard[Take];
			Out.push_back({ Take, Of.Of.Family, Of.Of.Db + Db, At });
		}
	};
}
