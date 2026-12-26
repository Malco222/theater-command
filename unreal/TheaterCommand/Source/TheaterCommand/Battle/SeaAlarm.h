#pragma once

#include "Battle/SeaShow.h"
#include "Battle/ShipAlarm.h"

#include <cmath>
#include <functional>
#include <string>
#include <vector>

/**
 * What a sea battle tells its ships' alarms (Battle/ShipAlarm.h; the ship list's row "shipalarm"): the blows, ends and
 * sonar finds as the show plays them, and each frame every ship with what threatens her. Plain C++, so that the cloud test
 * (Tools/ship_alarm) plays the recorded battles through what the game plays them through. Read only: the show and the
 * battle never hear of it.
 */
namespace SeaAlarm
{
	/** One of the show's effects. bSkip: a picture run skips ahead, nothing is heard; a ship's end still counts. */
	inline void Hear(const SeaShow::Fx& E, const SeaShow::Show& Show, double Now, bool bSkip, ShipAlarm::Watch& Alarm)
	{
		if (!Alarm.bOn) return;
		if (E.Kind == SeaShow::FxKind::Sink && (E.What == "explode" || E.What == "break")) Alarm.Lost(E.Key); // (no one is left to sound it)
		if (bSkip) return;
		if (E.Kind == SeaShow::FxKind::TorpedoHit) Alarm.Struck(E.Key, true, Now);
		if (E.Kind == SeaShow::FxKind::ShellHit || E.Kind == SeaShow::FxKind::BombHit)
		{
			// (a torpedo from the air is told as a BombHit; a bomb's weight is not told: a dive bomber's half a ton, a level
			// bomber's from the coast half that)
			const SeaShow::ShipOut* Hurt = Show.Ship(E.Key);
			const std::string Kind = E.Kind == SeaShow::FxKind::ShellHit ? "shell" : E.What == "torpedo" ? "torpedo" : "bomb";
			const double Size = Kind != "bomb" || E.Size > 0.0 ? E.Size : E.What == "dive" ? 500.0 : 250.0;
			Alarm.Struck(E.Key, Hurt && ShipAlarm::HeavyBlow(Kind, Size, Hurt->Class), Now);
		}
		if (E.Kind == SeaShow::FxKind::Sound && E.What == "sea_asdic_ping") Alarm.Found(E.Key, Now);
	}

	/** Every ship as the alarms look at her. Metres: from the ear to a place on the sea; Burns: whether the stage draws fires
	 * on her; Faint: whether a torpedo's track is all but none (an oxygen or an electric one's). */
	inline std::vector<ShipAlarm::Ship> Ships(const SeaShow::Show& Show, const ShipAlarm::Watch& Alarm, const std::function<double(double X, double Y)>& Metres,
	                                          const std::function<bool(int Ship)>& Burns, const std::function<bool(int Track)>& Faint)
	{
		constexpr double Deg = 3.14159265358979323846 / 180.0, Clear = 60.0;
		const bool bPlanes = Alarm.Has("planes"), bTorpedoes = Alarm.Has("torpedo"), bFires = Alarm.Has("fire");
		std::vector<ShipAlarm::Ship> Out;
		Out.reserve(Show.Ships().size());
		for (const SeaShow::ShipOut& Ship : Show.Ships())
		{
			ShipAlarm::Ship One;
			One.Key = Ship.Key;
			One.Nation = Ship.Nation;
			One.Class = Ship.Class;
			One.Metres = Metres(Ship.At.X, Ship.At.Y);
			One.bUp = Ship.bShown && Ship.Doing != SeaShow::Fate::Gone && Ship.Down < 0.35 && Ship.Under < 0.6;
			One.bSinking = Ship.bShown && Ship.Doing == SeaShow::Fate::Sinking && !Ship.bPrize;
			One.Down = Ship.Doing == SeaShow::Fate::Gone ? 1.0 : Ship.Under; // (as the player sees her go: no groaning once the sea has closed over her)
			if (One.bUp && !One.bSinking)
			{
				One.bFire = bFires && (Ship.bBurning || Burns(Ship.Key));
				for (const SeaShow::PlaneOut& Plane : Show.Planes())
					if (bPlanes && Plane.Side != Ship.Side && Plane.bShown && !Plane.bFalling) One.Planes = std::min(One.Planes, std::hypot(Plane.At.X - Ship.At.X, Plane.At.Y - Ship.At.Y));
				for (const SeaShow::TorpOut& Torp : Show.Torpedoes())
				{
					if (!bTorpedoes || Torp.Side == Ship.Side) continue;
					const double Way = Ship.Heading * Deg;
					const double T = ShipAlarm::RunsAtHer({ Torp.At.X, Torp.At.Y, Torp.Speed * std::sin(Torp.Heading), Torp.Speed * std::cos(Torp.Heading) },
					                                      { Ship.At.X, Ship.At.Y, Ship.Speed * std::sin(Way), Ship.Speed * std::cos(Way) }, Ship.Long, Clear);
					double& Soonest = Faint(Torp.Key) ? One.FaintTorpedo : One.Torpedo;
					Soonest = std::min(Soonest, T);
				}
			}
			Out.push_back(std::move(One));
		}
		return Out;
	}
}
