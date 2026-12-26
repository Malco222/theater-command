#include "Battle/HullSeaRide.h"

#include <algorithm>
#include <cmath>

namespace HullSea
{
	void Riders::Begin(double Wind, double Toward, uint64_t Seed, const DrawnWater* Real)
	{
		End();
		Sea.Level.Begin(std::max(Wind, 0.5), Toward, Seed);
		Drawn = Real;
		All.Begin(&Sea, Toward);
		bOn = true;
	}

	void Riders::End()
	{
		All.Clear();
		Ships.clear();
		Sea.Real = Drawn = nullptr;
		bOn = false;
	}

	void Riders::Shape(int Key, double Long, double Rake)
	{
		Known& Her = Ships[Key];
		Her.Long = Long;
		Her.Rake = Rake;
	}

	void Riders::Came(int Key, double X, double Y)
	{
		Known& Her = Ships[Key];
		Her.CameX = X;
		Her.CameY = Y;
	}

	void Riders::Step(double Now, double EyeX, double EyeY, int LookAt)
	{
		Sea.Real = Drawn && Drawn->Shown() ? Drawn : nullptr;
		if (!Sea.Real)
		{
			Sea.Level.SetTime(Now);
		}
		All.Look(Sea.Real != nullptr, EyeX, EyeY, LookAt);
	}

	void Riders::Ride(double T, double TurnHeel, SeaShow::ShipOut& Her)
	{
		if (!bOn)
		{
			return;
		}
		Known& Mine = Ships[Her.Key];
		Ask Now;
		Now.Key = Her.Key;
		Now.X = Her.At.X;
		Now.Y = Her.At.Y;
		Now.Heading = Her.Heading * (3.14159265358979323846 / 180.0);
		Now.Speed = Her.Speed;
		Now.Long = Mine.Long > 0.0 ? Mine.Long : Her.Long;
		Now.Beam = Her.Beam;
		Now.Rake = Mine.Rake;
		Now.TurnHeel = TurnHeel;
		Now.Made = std::clamp(Her.Wake * 1.2, 0.0, 1.0); // (as ASeaBattle::GatherWakes has it)
		// (one that is lost runs on for a while, and the sea on her side with her: gone at once, it left her bare in the very moment
		// the camera turns to her. It goes over some seconds, or as she leans over, and does not come back)
		Now.bLost = Her.Doing == SeaShow::Fate::Sinking;
		if (!Now.bLost || Mine.LostAt < 0.0 || T < Mine.LostAt)
		{
			Mine.LostAt = Now.bLost ? T : -1.0;
			Mine.Shows = 1.0;
		}
		else
		{
			const double Lost = std::max(T - Mine.LostAt, Her.Down * Her.DownFor), Lasts = Her.How == "explode" || Her.How == "break" ? 4.0 : 14.0;
			Mine.Shows = std::min(Mine.Shows, std::clamp(1.5 * (1.0 - Lost / Lasts), 0.0, 1.0) * std::clamp((22.0 - std::fabs(Mine.More.Heel)) / 12.0, 0.0, 1.0));
		}
		Now.Shows = Mine.Shows;
		Now.bSide = Her.bShown && (Her.Doing == SeaShow::Fate::Line || Her.Doing == SeaShow::Fate::Limping || (Now.bLost && Now.Shows > 0.0));
		Now.MoreHeel = Mine.More.Heel;
		Now.MorePitch = Mine.More.Pitch;
		Now.MoreHeave = Mine.More.Heave;
		Usual(Now, Sea.Significant());
		Sea.PastX = Mine.CameX;
		Sea.PastY = Mine.CameY;
		Mine.Told = All.Move(T, Now);
		Her.Heel = Mine.Told.Heel;
		Her.Pitch = Her.SeaPitch = Mine.Told.Pitch;
		Her.Heave = Mine.Told.Heave;
		const HullSea::Ship* Is = All.Of(Her.Key);
		Her.StemSea = Is ? Is->AtStem : 0.0;
	}

	HullSea::Ride Riders::Told(int Key) const
	{
		const auto It = Ships.find(Key);
		return It == Ships.end() ? HullSea::Ride() : It->second.Told;
	}

	void Riders::More(int Key, const HullSea::Ride& Also)
	{
		Ships[Key].More = Also;
	}

	void Riders::Tell(int Key, FleetWake::Ship& Her) const
	{
		if (bOn)
		{
			HullSea::Tell(All.Of(Key), Sea.Real != nullptr, Her);
		}
	}
}
