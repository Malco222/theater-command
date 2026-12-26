#pragma once

#include "Battle/HullSeaRide.h"
#include "Battle/ShipRock.h"

#include <algorithm>
#include <cmath>
#include <string>

/**
 * THE SEA AGAINST THE SHIPS UNDER AN AIR BATTLE (the row "flyHullSea"; the owner, 25 December 2026, of ships at sea: "Make the
 * waves dynamic hitting the hull", "So it just isn't gliding"; Battle/HULL-SEA.md, AIR-SCENE.md item 213): what is the air
 * battles' own of it, in plain C++20 with no engine (Tools/hull_sea tests it). Battle/AirStageHull draws it.
 *
 * A ship under an air battle keeps her place, and the water goes past her (Battle/AirWakes). So she meets the waves as fast as
 * she steams: the waves are asked for where she would have come to by now. Near the eye they carry her in place of ShipRock's
 * table of swings; what a blow does to her stays ShipRock's and lies on top. A raid is mostly seen from kilometres off, and
 * there nobody can tell the one from the other: past Far nothing at all is worked out.
 */
namespace AirHullSea
{
	/** [EST] How far from the eye the waves begin to carry her in place of the table, and from where on they do so wholly (metres).
	 * At 3,500 m half a degree of roll on a cruiser is a tenth of a point of the picture. */
	inline constexpr double Far = 3500.0, Near = 2500.0;

	/** The share of the waves in how she lies, so far from the eye. */
	inline double ShareAt(double Off)
	{
		const double T = std::clamp((Far - Off) / (Far - Near), 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}

	/** A ship at her place: the board's metres (X east, Y north), her heading in radians clockwise from north. */
	struct Berth
	{
		int Key = 0;
		std::string Class;
		double X = 0.0, Y = 0.0, Face = 0.0;
		double Long = 100.0, Beam = 12.0;
		double Speed = 0.0, Came = 0.0; // metres a second, and how far she has come by now (AirWakes)
		double Flank = 16.0;            // the speed at which she makes all her wake (AirWakes)
		bool bAfloat = true;            // (false: she is going down, and the water at her side goes from her: Riders::Ride)
		std::string How;                // how she goes down (ShipEnd's word; none afloat)
	};

	/** How the waves have her lie now, as AAirStage lays a ship (ShipRock::Lean: list plus lowers her port side, trim plus her
	 * bow). After Of.Step for this moment. */
	inline ShipRock::Lean Carry(HullSea::Riders& Of, double Now, const Berth& Her)
	{
		SeaShow::ShipOut Out;
		Out.Key = Her.Key;
		Out.Class = Her.Class;
		Out.At.X = Her.X;
		Out.At.Y = Her.Y;
		Out.Heading = Her.Face * (180.0 / 3.14159265358979323846);
		Out.Speed = Her.Speed;
		Out.Wake = std::clamp(Her.Speed / std::max(Her.Flank, 1.0), 0.0, 1.0);
		Out.Long = Her.Long;
		Out.Beam = Her.Beam;
		Out.Doing = Her.bAfloat ? SeaShow::Fate::Line : SeaShow::Fate::Sinking;
		Out.How = Her.How;
		Out.bShown = true;
		Of.Came(Her.Key, std::sin(Her.Face) * Her.Came, std::cos(Her.Face) * Her.Came);
		Of.Ride(Now, 0.0, Out);
		ShipRock::Lean Lies;
		Lies.List = -Out.Heel;
		Lies.Trim = -Out.Pitch;
		Lies.Heave = Out.Heave;
		return Lies;
	}

	/** Table: how ShipRock has her lie, its swell with it; Blows: what her blows do to her alone; Waves: Carry's. Share: ShareAt's;
	 * Keeps: how much of the sea's ride she still has (less and less as she fills). */
	inline ShipRock::Lean Mixed(const ShipRock::Lean& Table, const ShipRock::Lean& Blows, const ShipRock::Lean& Waves, double Share, double Keeps)
	{
		auto Of = [&](double T, double B, double W) { return T + (B + W * Keeps - T) * Share; };
		ShipRock::Lean Lies;
		Lies.List = Of(Table.List, Blows.List, Waves.List);
		Lies.Trim = Of(Table.Trim, Blows.Trim, Waves.Trim);
		Lies.Heave = Of(Table.Heave, Blows.Heave, Waves.Heave);
		return Lies;
	}
}
