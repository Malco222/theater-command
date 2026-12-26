#pragma once

#include "Battle/HullSea.h"
#include "Battle/SeaClose.h"
#include "Battle/SeaDeluge.h"
#include "Battle/SeaShow.h"
#include "Battle/SeaSplashRows.h"
#include "Battle/ShipCrewFleet.h"

#include <cmath>
#include <functional>
#include <vector>

/**
 * What a sea battle tells the ear beside its ships (Battle/SeaClose.h; the ship list's row "seaclose"): the waves that strike
 * a side, the shells and bombs that miss, the aircraft that go in, the ships that go down and the men who run. Plain C++, so
 * that the cloud test (Tools/sea_close) plays the recorded battles through what the game plays them through. Read only: the
 * show and the battle never hear of it.
 */
namespace SeaClose
{
	/** Metres from the ear to a place on the show's ground. */
	using Metres = std::function<double(const Place& At)>;

	/** This step's waves against the ships' sides. */
	inline std::vector<Blow> Blows(const std::vector<HullSea::Hit>& Hits, const Metres& Off)
	{
		std::vector<Blow> Out;
		Out.reserve(Hits.size());
		for (const HullSea::Hit& Hit : Hits)
		{
			const Place At{ Hit.X, Hit.Y, Hit.Z };
			Out.push_back({ At, Hit.Strength, Off(At) });
		}
		return Out;
	}

	/** One of the show's effects. bRows: whether its columns are drawn by the splash rows of their own (as the scene draws
	 * them); Fast: how many times as fast as life the battle runs. */
	inline void Hear(const SeaShow::Fx& E, double Now, bool bRows, double Fast, const Metres& Off, Ears& To)
	{
		const Place At{ E.At.X, E.At.Y, 0.0 };
		if (E.Kind == SeaShow::FxKind::Splash || E.Kind == SeaShow::FxKind::NearMiss)
		{
			const char* Row = E.Kind == SeaShow::FxKind::Splash ? SeaSplashRows::Shell(E.What, E.Size, bRows) : SeaSplashRows::NearMiss(E.What, bRows);
			To.Column(Now, SeaDeluge::HighOf(Row), At, Off(At), Fast);
		}
		else if (E.Kind == SeaShow::FxKind::Ditch)
		{
			To.Ditched(Now, At, Off(At), Fast);
		}
	}

	/** The ships that are going down, and those that are gone (a prize stays afloat). */
	inline std::vector<Sinking> Sinkings(const SeaShow::Show& Show, const Metres& Off)
	{
		std::vector<Sinking> Out;
		for (const SeaShow::ShipOut& Ship : Show.Ships())
		{
			const bool bGone = Ship.Doing == SeaShow::Fate::Gone;
			if (Ship.bShown && !Ship.bPrize && (bGone || Ship.Doing == SeaShow::Fate::Sinking))
			{
				const Place At{ Ship.At.X, Ship.At.Y, 0.0 };
				Out.push_back({ Ship.Key, bGone ? 1.0 : Ship.Under, Off(At), At });
			}
		}
		return Out;
	}

	/** A place in a ship's own frame (metres ahead of amidships, to starboard, over her waterline) on the show's ground. */
	inline Place Aboard(const SeaShow::ShipOut& Ship, const ShipCrew::Place& At)
	{
		const double Way = Ship.Heading * 3.14159265358979323846 / 180.0, Ax = std::sin(Way), Ay = std::cos(Way);
		return { Ship.At.X + Ax * At.X + Ay * At.Y, Ship.At.Y + Ay * At.X - Ax * At.Y, At.Z };
	}

	/** A ship's men on their way to their posts and her steel doors, added to those of the ships before her. */
	inline void Feet(const SeaShow::ShipOut& Ship, const std::vector<ShipCrew::Runner>& Running, const std::vector<ShipCrew::DoorNow>& Hers, const Metres& Off, std::vector<Runner>& Men, std::vector<Door>& Doors)
	{
		for (const ShipCrew::Runner& Man : Running)
		{
			const Place At = Aboard(Ship, Man.Feet);
			Men.push_back({ At, Off(At), Man.bLadder });
		}
		for (size_t K = 0; K < Hers.size(); ++K)
		{
			const Place At = Aboard(Ship, Hers[K].Sill);
			Doors.push_back({ Ship.Key * 64 + Hers[K].Number, Hers[K].Open, Off(At), At });
		}
	}
}
