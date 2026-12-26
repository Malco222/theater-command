#include "Battle/AirWakes.h"

#include <algorithm>
#include <cmath>

namespace AirWakes
{
	namespace
	{
		/** A mark of her way every so many metres; how much of it is kept (SeaFoam lays 1,100 m of it, and 75 s); and what her
		 * speed is a share of, in how much water she makes: as SeaShow has it for a ship at three quarters of her best. */
		constexpr double Apart = 15.0, Kept = 1250.0, KeptFor = 110.0, Flank = 16.0;
		/** The fleet's turn: ships under attack don't hold a course, and a wake in a slow curve shows it. All turn together, for all
		 * point the same way. 1 / metres, to port. */
		constexpr double Bend = 1.0 / 1900.0;
	}

	double Steams(const std::string& Class)
	{
		// (25 knots; a submarine on the surface 16, a merchant or an old auxiliary 10)
		return Class == "ss" ? 8.2 : Class == "ag" || Class == "mv" ? 5.1 : 12.9;
	}

	void Fleet::Always(Ship& Her) const
	{
		Her.Path.clear();
		if (Her.Speed <= 0.3)
		{
			return;
		}
		for (int K = static_cast<int>(std::min(Kept, KeptFor * Her.Speed) / Apart); K >= 0; --K)
		{
			const double Back = K * Apart;
			Her.Path.push_back({ Her.Along - Back, Clock - Back / Her.Speed, Her.Speed });
		}
	}

	void Fleet::Join(int Key, const std::string& Class, double Now)
	{
		if (Ships.count(Key) > 0)
		{
			return;
		}
		if (!bBegun)
		{
			bBegun = true;
			Clock = Now;
		}
		Ship& Her = Ships[Key];
		Her.Full = Her.Speed = Steams(Class);
		// (each her own place on the foam's pattern)
		Her.Along = 1000.0 + 137.0 * (Key & 63);
		Always(Her);
	}

	void Fleet::Struck(int Key, const std::string& Strike)
	{
		const auto Found = Ships.find(Key);
		if (Found == Ships.end() || Found->second.Keeps <= 0.0)
		{
			return;
		}
		// (a torpedo lets the sea in, and into her engine rooms as often as not; a bomb starts fires that take the air from her
		// boilers. A ship the battle keeps afloat goes on at a third of her speed at the least)
		Found->second.Keeps = std::max(Found->second.Keeps * (Strike == "torpedo" ? 0.55 : 0.8), 0.34);
	}

	void Fleet::Lost(int Key, const std::string& How)
	{
		const auto Found = Ships.find(Key);
		if (Found != Ships.end())
		{
			Found->second.Keeps = 0.0;
			Found->second.Loses = How == "explode" || How == "break" ? 9.0 : 26.0;
		}
	}

	void Fleet::Advance(double Now)
	{
		const double On = Now - Clock;
		const bool bLeapt = On < 0.0 || On > 120.0;
		Clock = Now;
		for (auto& [Key, Her] : Ships)
		{
			const double Goal = Her.Full * Her.Keeps;
			if (bLeapt)
			{
				Her.Speed = Goal;
				Always(Her);
				continue;
			}
			// (in steps of a second at the most, each to where the sums have her at its end, so that any run of frames lays the same)
			double T = Now - On;
			while (T < Now)
			{
				const double Step = std::min(1.0, Now - T), Falls = std::exp(-Step / Her.Loses);
				const double Speed = Goal + (Her.Speed - Goal) * Falls, Came = Goal * Step + (Her.Speed - Goal) * Her.Loses * (1.0 - Falls);
				const double Next = Her.Path.empty() ? Her.Along : Her.Path.back().Along + Apart;
				for (double Along = Next; Along <= Her.Along + Came && Came > 0.0; Along += Apart)
				{
					const double Share = std::clamp((Along - Her.Along) / Came, 0.0, 1.0);
					Her.Path.push_back({ Along, T + Share * Step, Her.Speed + (Speed - Her.Speed) * Share });
				}
				Her.Along += Came;
				Her.Speed = Speed;
				T = Step < 1.0 ? Now : T + Step;
			}
			size_t Old = 0;
			while (Old < Her.Path.size() && (Her.Along - Her.Path[Old].Along > Kept || Now - Her.Path[Old].T > KeptFor))
			{
				++Old;
			}
			Her.Path.erase(Her.Path.begin(), Her.Path.begin() + static_cast<std::ptrdiff_t>(Old));
		}
	}

	double Fleet::SpeedOf(int Key) const
	{
		const auto Found = Ships.find(Key);
		return Found == Ships.end() ? 0.0 : Found->second.Speed;
	}

	double Fleet::CameOf(int Key) const
	{
		const auto Found = Ships.find(Key);
		return Found == Ships.end() ? 0.0 : Found->second.Along;
	}

	void Fleet::Lay(const std::vector<Berth>& At, FleetWake::Scene& Out) const
	{
		Out.Now = Clock;
		Out.Ships.clear();
		Out.Tracks.clear();
		Out.Patches.clear();
		for (const Berth& Here : At)
		{
			const auto Found = Ships.find(Here.Key);
			if (Found == Ships.end())
			{
				continue;
			}
			const Ship& Her = Found->second;
			FleetWake::Ship Made;
			Made.Key = Here.Key;
			Made.X = Here.X;
			Made.Y = Here.Y;
			Made.AheadX = Here.AheadX;
			Made.AheadY = Here.AheadY;
			Made.Long = Here.Long;
			Made.Beam = Here.Beam;
			Made.Speed = Her.Speed;
			Made.Made = std::clamp(1.2 * Her.Speed / Flank, 0.0, 1.0);
			Made.bUnderWay = Her.Speed > 0.12 * Flank;
			// (her way back from her stern, bent as she turns: the place S metres back along a circle that touches her)
			const double SternX = Here.X - Here.AheadX * 0.48 * Here.Long, SternY = Here.Y - Here.AheadY * 0.48 * Here.Long;
			auto Step = [&](double Along, double T, double Speed)
			{
				const double S = Her.Along - Along, Back = std::sin(Bend * S) / Bend, Port = (1.0 - std::cos(Bend * S)) / Bend;
				FleetWake::Step& P = Made.Path.emplace_back();
				P.X = SternX - Here.AheadX * Back - Here.AheadY * Port;
				P.Y = SternY - Here.AheadY * Back + Here.AheadX * Port;
				P.T = T;
				P.Along = Along;
				P.Made = std::clamp(1.4 * Speed / Flank, 0.0, 1.0);
				P.Speed = Speed;
			};
			for (const Mark& M : Her.Path)
			{
				Step(M.Along, M.T, M.Speed);
			}
			if (Made.Path.empty() || Her.Along - Her.Path.back().Along > 0.5)
			{
				Step(Her.Along, Clock, Her.Speed);
			}
			else if (Made.bUnderWay)
			{
				Made.Path.back().T = Clock;
			}
			if (Made.bUnderWay || Made.Path.size() >= 2)
			{
				Out.Ships.push_back(std::move(Made));
			}
		}
	}
}
