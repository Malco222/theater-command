#pragma once
// A ship's end as the stage would lay it (AAirStage::GoesDown), for the programs that have no stage: her pace, the side she lists
// to and the end that goes first come from dice of her own here, not from Battle/Fates, within the same bounds.

#include "Battle/SeaDirector.h"

#include <cmath>
#include <map>
#include <string>

namespace DirectorBench
{
	struct Doom : SeaDirector::Doom
	{
		struct Began
		{
			double At = 0.0, Pace = 1.0;
			ShipEnd::Hers Is;
		};
		std::map<int, Began> All;

		/** The show's Sink effect. */
		void Sink(const SeaShow::ShipOut& Ship, const std::string& How, double BattleT)
		{
			if (All.count(Ship.Key)) return;
			auto Dice = [&Ship](int N) { const double X = std::sin(Ship.Key * 12.9898 + N * 78.233) * 43758.5453; return X - std::floor(X); };
			Began B;
			B.At = BattleT;
			B.Is.How = How == "capsize" || How == "explode" || How == "break" || How == "burn" ? How : "sink";
			B.Is.Side = Dice(1) < 0.5 ? -1.0 : 1.0;
			B.Is.Down = B.Is.How == "explode" ? (Dice(2) < 0.6 ? 1.0 : -1.0) : Dice(2) < 0.38 ? 1.0 : Dice(2) < 0.76 ? -1.0 : 0.15 * B.Is.Side;
			B.Is.Beam = Ship.Beam;
			B.Is.High = 0.17 * Ship.Long;
			B.Is.bTorn = B.Is.How == "explode";
			B.Is.bFlat = Ship.Class == "cv" || Ship.Class == "cvl" || Ship.Class == "cve";
			B.Pace = B.Is.How == "explode" ? 0.8 + 0.5 * Dice(3) : 0.7 + 0.8 * Dice(3);
			All[Ship.Key] = B;
		}
		bool Goes(int Key, double BattleT, ShipEnd::Hers& Out, double& OutT, double& OutPace) const override
		{
			const auto Of = All.find(Key);
			if (Of == All.end() || BattleT < Of->second.At) return false;
			Out = Of->second.Is;
			OutPace = Of->second.Pace;
			OutT = (BattleT - Of->second.At) / OutPace;
			return ShipEnd::Lies(Out, OutT).Depth < Out.High + 25.0;
		}
	};
}
