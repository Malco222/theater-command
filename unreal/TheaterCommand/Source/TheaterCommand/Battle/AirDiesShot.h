// The picture of an engine dying: the picture run's "10b-engine-dies" (AIR-SCENE.md item 122, "The picture of the
// moment"). Which bomber the run's eye goes to, and when her picture is taken. Plain C++, for Unreal and the tests alike.
#pragma once

#include "Battle/AirShow.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace AirDiesShot
{
	/** One engine seen to die on a bomber that flies on. */
	struct Found
	{
		int Key = -1, Group = 0;
		int Engine = 0;      // numbered from the port outer, as PlaneOut::DeadEngines
		int Engines = 0;     // how many she has
		double Hand = 1.0;   // +1 a starboard engine, -1 a port one: the side the eye goes to
		double AtAir = 0.0;  // the air time it was seen dead
		double Bank0 = 0.0;  // her bank the frame before, degrees, right wing down
	};

	/** The least her wing is down toward the dead engine, degrees, for her picture to be taken. */
	constexpr double WingLeast = 3.0;

	/**
	 * Air seconds from an engine's death to its picture, by the show's own numbers (Show::SetEngineOut): her feathered
	 * airscrew's blades have shown for a good third of what was left of its run down and still turn, and her wing is
	 * down toward it, only just begun on its way back. As shipped 1.9: the wing 7.3 of its 8 degrees down, the
	 * airscrew at an eighth of its speed, a turn and a half an air second.
	 */
	inline double After(const AirShow::Show& Show)
	{
		const double Seen = 1.0 - std::sqrt(std::max(1e-3, std::min(1.0, Show.ScrewSeenUnder)));
		return std::max(Show.EngineDropIn + 0.2, Show.ScrewRunDown * (Seen + 0.38 * (1.0 - Seen)));
	}

	/** Every aircraft's dead engines as last seen, and whether one's death has been found. */
	class Watch
	{
	public:
		/**
		 * One frame's aircraft, At air seconds. True on the frame a bomber shown and flying, her bay shut, is first
		 * seen with an engine dead that was not the frame before: her first, off her centre line, of two or more. Out
		 * is then hers. With bFree false (the formations have not met, or the eye is another
		 * picture's) the frame is only taken note of. Once one is found no other is, until Again.
		 */
		bool See(const std::vector<AirShow::PlaneOut>& Planes, double At, bool bFree, Found& Out)
		{
			bool bGot = false;
			for (const AirShow::PlaneOut& P : Planes)
			{
				const auto Was = Dead.find(P.Key);
				const auto BankWas = Bank.find(P.Key);
				const double Bank0 = BankWas != Bank.end() ? BankWas->second : P.Bank;
				Bank[P.Key] = P.Bank;
				int Engine = 0;
				if (Was != Dead.end())
				{
					for (const int One : P.DeadEngines)
					{
						if (Engine == 0 && std::find(Was->second.begin(), Was->second.end(), One) == Was->second.end()) Engine = One;
					}
				}
				Dead[P.Key] = P.DeadEngines;
				if (Engine == 0 || bGot || bFound || !bFree || P.bFighter || !P.bShown || P.bFalling || P.bOnGround || P.Bay > 0.0) continue;
				auto Ys = EngineY.find(P.Model);
				if (Ys == EngineY.end())
				{
					std::vector<double> Y;
					for (const AirShow::Vec& E : AirShow::ShapeOf(P.Model, false).Engines) Y.push_back(E.Y);
					Ys = EngineY.emplace(P.Model, Y).first;
				}
				const int All = static_cast<int>(Ys->second.size());
				// (her first: the other airscrews all still discs beside the one that runs down, and her wing's drop its own)
				if (All < 2 || Engine > All || P.DeadEngines.size() != 1) continue;
				const double Y = Ys->second[static_cast<size_t>(Engine - 1)];
				if (std::fabs(Y) <= 0.5) continue;
				Out.Key = P.Key;
				Out.Group = P.Group;
				Out.Engine = Engine;
				Out.Engines = All;
				Out.Hand = Y > 0.0 ? 1.0 : -1.0;
				Out.AtAir = At;
				Out.Bank0 = Bank0;
				bGot = bFound = true;
			}
			return bGot;
		}
		/** The one found fell, or went out of sight, before her picture: the next one's death is looked for. */
		void Again() { bFound = false; }

	private:
		std::map<int, std::vector<int>> Dead;
		std::map<int, double> Bank;
		std::map<std::string, std::vector<double>> EngineY; // each model's engines across her span, metres to starboard
		bool bFound = false;
	};

	/**
	 * Whether the one found can still have her picture: shown, flying, her bay shut. OutNth is then where her dead
	 * engine stands in PlaneOut::DeadEngines (and so in DeadTurned), -1 if it is not there.
	 */
	inline bool Flies(const std::vector<AirShow::PlaneOut>& Planes, const Found& Of, const AirShow::PlaneOut*& OutPlane, int& OutNth)
	{
		OutPlane = nullptr;
		OutNth = -1;
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (P.Key != Of.Key) continue;
			if (!P.bShown || P.bFalling || P.bOnGround || P.Bay > 0.0) return false;
			OutPlane = &P;
			for (size_t N = 0; N < P.DeadEngines.size(); ++N)
			{
				if (P.DeadEngines[N] == Of.Engine) OutNth = static_cast<int>(N);
			}
			return true;
		}
		return false;
	}

	/** What the picture run does with the one found, a frame at a time. */
	enum class Step { Wait, Take, LetGo };

	/**
	 * The one found, At air seconds: Wait until After(Show) from her engine's death; then Take, if the picture shows
	 * what it is for (her dead airscrew feathered, its blades seen, her wing WingLeast or more down toward it), and
	 * LetGo if not, or if she has fallen, gone out of sight or opened her bay meanwhile: the next death is then looked
	 * for (Watch::Again). OutToward is her wing toward the dead engine, degrees; OutTurned her airscrew
	 * (PlaneOut::DeadTurned; -2 where none is told).
	 */
	inline Step Due(const std::vector<AirShow::PlaneOut>& Planes, const Found& Of, double At, double AfterS, double& OutToward, double& OutTurned)
	{
		OutToward = 0.0;
		OutTurned = -2.0;
		const AirShow::PlaneOut* Her = nullptr;
		int Nth = -1;
		if (!Flies(Planes, Of, Her, Nth)) return Step::LetGo;
		if (At < Of.AtAir + AfterS) return Step::Wait;
		OutToward = Of.Hand * (Her->Bank - Of.Bank0);
		if (Nth >= 0 && Nth < static_cast<int>(Her->DeadTurned.size())) OutTurned = Her->DeadTurned[static_cast<size_t>(Nth)];
		return Her->bFeathered && OutTurned >= 0.0 && OutToward >= WingLeast ? Step::Take : Step::LetGo;
	}
}
