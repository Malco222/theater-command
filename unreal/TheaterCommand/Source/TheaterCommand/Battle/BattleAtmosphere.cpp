#include "Battle/BattleAtmosphere.h"

#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>

namespace BattleAtmosphere
{
	const char* const BedName[Beds] = { "men_far", "guns_far", "armour_far", "wind_deep", "sea_heavy", "ship_under_way", "naval_guns_far", "slipstream", "formation_far", "flak_far", "fighters_far" };

	bool Rules::Read(const std::string& JsonText, std::string& OutError)
	{
		LandJson::Json Told;
		if (!LandJson::Parse(JsonText, Told, OutError)) return false;
		const LandJson::Json& Air = Told["air"];
		for (int B = 0; B < Beds; ++B) FullDb[B] = Air["fullDb"][BedName[B]].Num(FullDb[B]);
		const auto Take = [&Air](const char* Name, double& Into) { Into = Air[Name].Num(Into); };
		Take("windInFightDb", WindInFight);
		Take("gunsInFightDb", GunsInFight);
		Take("menFrom", MenFrom);
		Take("menWhole", MenWhole);
		Take("low", Low);
		Take("high", High);
		Take("shipNear", ShipNear);
		Take("shipFar", ShipFar);
		Take("planeNear", PlaneNear);
		Take("planeFar", PlaneFar);
		return true;
	}

	namespace
	{
		double Share(double X, double From, double To) { return std::clamp((X - From) / std::max(1e-6, To - From), 0.0, 1.0); }

		/** A level by a share of itself: whole at 1, 6 dB down at a half, silent at 0. */
		double By(double Db, double Part) { return Part <= 0.001 ? Off : Db + 20.0 * std::log10(std::min(1.0, Part)); }

		/** How much of a thing Far metres off is heard: whole within Near, none past Out, even steps a doubling between. */
		double Within(double Far, double Near, double Out)
		{
			if (Far <= Near) return 1.0;
			if (Far >= Out) return 0.0;
			return 1.0 - std::log(Far / Near) / std::log(Out / Near);
		}
	}

	void Levels(const Around& A, const Rules& R, double (&OutDb)[Beds])
	{
		std::fill(std::begin(OutDb), std::end(OutDb), Off);
		if (A.bOver) return;
		const double Meter = std::clamp(A.Meter, 0.0, 1.0);
		switch (A.Where)
		{
		case Scene::Land:
		{
			// (the loudest things of the wait are the barrage beyond the hills, the tanks coming up and the wind; once the
			// lines meet the men are heard over them)
			const double Down = Within(A.Far, R.Low, R.High);
			OutDb[Guns] = R.FullDb[Guns] + (A.bMet ? R.GunsInFight * Meter : 0.0);
			OutDb[Wind] = R.FullDb[Wind] + R.WindInFight * (A.bMet ? std::max(0.5, Meter) : 0.5 * Meter);
			OutDb[Armour] = By(R.FullDb[Armour], std::sqrt(std::clamp(A.Column, 0.0, 1.0)) * (0.35 + 0.65 * Down));
			if (A.bMet) OutDb[Men] = By(R.FullDb[Men], std::sqrt(std::clamp(A.Crowd, 0.0, 1.0)) * Share(Meter, R.MenFrom, R.MenWhole) * Down);
			break;
		}
		case Scene::Sea:
		{
			const double Aboard = Within(A.Far, R.ShipNear, R.ShipFar);
			OutDb[Sea] = R.FullDb[Sea];
			OutDb[Ship] = By(R.FullDb[Ship], Aboard);
			OutDb[NavalGuns] = R.FullDb[NavalGuns] + (A.bMet ? R.GunsInFight * Meter : 0.0);
			OutDb[Wind] = R.FullDb[Wind] + R.WindInFight * (A.bMet ? 1.0 : 0.6);
			// (men are heard on a ship that burns, close to)
			OutDb[Men] = By(R.FullDb[Men] - 5.0, std::clamp(A.Crowd, 0.0, 1.0) * Aboard);
			break;
		}
		case Scene::Air:
		{
			OutDb[Formation] = By(R.FullDb[Formation], std::sqrt(std::clamp(A.Stream, 0.0, 1.0)));
			OutDb[Slipstream] = By(R.FullDb[Slipstream], 0.12 + 0.88 * Within(A.Far, R.PlaneNear, R.PlaneFar));
			OutDb[Flak] = By(R.FullDb[Flak], std::clamp(A.Bursts, 0.0, 1.0));
			if (A.bMet) OutDb[Fighters] = By(R.FullDb[Fighters], Share(Meter, 0.02, 0.5));
			break;
		}
		}
	}

	// The mixer

	/** A loop comes and goes over about this long, as the battles' other beds do. */
	static constexpr float RideSeconds = 1.2f;

	Mixer::Mixer() : Loops(Beds, RideSeconds) {}

	void Mixer::Tell(const Around& A)
	{
		double Db[Beds];
		Levels(A, R, Db);
		for (int B = 0; B < Beds; ++B) Loops.Want(B, Db[B] <= Off ? 0.0f : static_cast<float>(std::pow(10.0, Db[B] / 20.0)));
	}
}
