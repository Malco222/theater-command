#include "Battle/LandKeepUp.h"

#include "Battle/LandGeneralEye.h"

#include <algorithm>
#include <cmath>

namespace LandKeepUp
{
	namespace
	{
		const Unit* Find(const std::vector<Unit>& Units, int Id)
		{
			for (const Unit& U : Units)
			{
				if (U.Id == Id) return &U;
			}
			return nullptr;
		}

		/** How much a unit counts for a place so far from it. */
		double Near(const Unit& U, double X, double Y, double Reach)
		{
			return std::max(0.0, 1.0 - std::hypot(U.X - X, U.Y - Y) / Reach);
		}
	}

	std::vector<Unit> Read(const LandFeed::Recording& Rec, const std::vector<LandCommand::Tag>& Tags, double Battle)
	{
		std::vector<Unit> Out;
		const LandFeed::View* V = Rec.ViewAt(Battle);
		if (!V) return Out;
		for (const LandCommand::Tag& T : Tags)
		{
			if (T.Says == LandCommand::Chip::Gone) continue;
			// (an enemy whose place he does not know yet is no place to look at)
			if (!T.bMine && (!T.bKnown || T.bHidden || T.bRanged)) continue;
			if (T.bMine && (T.Kind == "art" || T.Team == "mor" || T.State == "routing" || T.State == "gone" || T.State == "withdrawn")) continue;
			Unit U;
			U.Id = T.Block;
			U.X = T.X;
			U.Y = T.Y;
			U.bMine = T.bMine;
			U.Worth = LandGeneralEye::OpenWorth(T.Kind, std::max(T.Drawn, T.Figures));
			for (const LandFeed::Unit& In : V->Units)
			{
				if (In.Id != T.Block) continue;
				U.bFighting = In.Engaged >= 0;
				U.Against = In.Engaged;
				break;
			}
			Out.push_back(U);
		}
		return Out;
	}

	void Keeper::Begin(double LookX, double LookY)
	{
		bOn = true;
		bPlaced = bAsked = false;
		++Count;
		Lead = Before = Rival = -1;
		Since = -1e9;
		X = WantX = LookX;
		Y = WantY = LookY;
		Vx = Vy = 0.0;
	}

	void Keeper::Take(int Unit)
	{
		if (!bOn || Unit < 0) return;
		Before = Lead;
		Lead = Unit;
		bAsked = true;
		Rival = -1;
		Since = -1e9;
	}

	void Keeper::Step(const std::vector<Unit>& Units, double AheadX, double AheadY, double Battle, double Real, bool bHandsOff)
	{
		if (!bOn) return;
		// (how much the place round each of his units draws the view)
		auto Draw = [&](const Unit& At)
		{
			double Sum = 0.0;
			for (const Unit& U : Units)
			{
				if (U.bMine) Sum += U.Worth * (U.bFighting ? Set.Fight : 1.0) * Near(U, At.X, At.Y, Set.Reach);
			}
			return Sum;
		};
		const Unit* With = Find(Units, Lead);
		if (With && !With->bMine)
		{
			// (he asked to see an enemy: the one of his own nearest to it is the company to stay with)
			const Unit* Nearest = nullptr;
			for (const Unit& U : Units)
			{
				if (U.bMine && (!Nearest || std::hypot(U.X - With->X, U.Y - With->Y) < std::hypot(Nearest->X - With->X, Nearest->Y - With->Y))) Nearest = &U;
			}
			With = Nearest;
			Lead = Nearest ? Nearest->Id : -1;
		}
		if (With && Since < -1e8) Since = Battle;
		const auto Apart = [&](const Unit& U, const Unit& From) { return std::hypot(U.X - From.X, U.Y - From.Y) > 0.5 * Set.Reach; };
		const Unit* Best = nullptr;
		double Most = 0.0;
		if (!With && !bPlaced)
		{
			// (its first company: the one before the lens already, for the view must not run off as the battle begins)
			for (const Unit& U : Units)
			{
				if (!U.bMine) continue;
				const double Far = std::hypot(U.X + AheadX - X, U.Y + AheadY - Y);
				if (!Best || Far < Most)
				{
					Best = &U;
					Most = Far;
				}
			}
		}
		else
		{
			// (a fight filmed long enough: the place it was at before is not the next one, where there is a third)
			const Unit* Old = Find(Units, Before);
			const bool bLong = With && With->bFighting && Battle - Since >= Set.Long;
			double Second = 0.0;
			const Unit* Other = nullptr;
			for (const Unit& U : Units)
			{
				if (!U.bMine || (With && !Apart(U, *With))) continue;
				const double Here = Draw(U);
				if (bLong && Old && U.bFighting && !Apart(U, *Old))
				{
					if (Here > Second)
					{
						Other = &U;
						Second = Here;
					}
				}
				else if (Here > Most)
				{
					Best = &U;
					Most = Here;
				}
			}
			if (With && Best && !(Most > (bLong && Best->bFighting ? Set.Nearly : Set.Better) * Draw(*With))) Best = nullptr;
			if (With && !Best && Other && Second > Set.Nearly * Draw(*With)) Best = Other;
		}
		const auto Over = [&](const Unit& To)
		{
			Before = Lead;
			With = &To;
			Lead = To.Id;
			Since = Battle;
			bAsked = false;
			Rival = -1;
		};
		if (!With && Best && (!bPlaced || bHandsOff))
		{
			// (the first, or the one it went with has run or is gone)
			Changed += bPlaced ? 1 : 0;
			Over(*Best);
		}
		else if (With && Best)
		{
			if (Rival < 0) RivalSince = Battle;
			Rival = Best->Id;
			if (bHandsOff && Battle - RivalSince >= Set.Sure && Battle - Since >= Set.Stays)
			{
				++Changed;
				Over(*Best);
			}
		}
		else Rival = -1;

		if (With)
		{
			// (the middle of what stands together there, in the lower part of the picture; and turned a little to the enemy they
			// are fighting where he stands to one side, no further than keeps them in it)
			const double Ahead = std::hypot(AheadX, AheadY);
			double Sum = 0.0, Mx = 0.0, My = 0.0, Side = 0.0;
			for (const Unit& U : Units)
			{
				if (!U.bMine) continue;
				const double W = (U.Id == With->Id ? 1.0 : 0.6 * Near(U, With->X, With->Y, std::max(1.0, Set.Fits * Ahead))) * U.Worth * (U.bFighting ? Set.Fight : 1.0);
				if (W <= 0.0) continue;
				Sum += W;
				Mx += W * U.X;
				My += W * U.Y;
				const Unit* Foe = U.bFighting ? Find(Units, U.Against) : nullptr;
				// (one it shells from far off is not in the picture anyway)
				if (Foe && Ahead > 0.0 && std::hypot(Foe->X - U.X, Foe->Y - U.Y) < 2.0 * Set.Reach)
				{
					Side += W * std::clamp(0.4 * ((Foe->X - U.X) * AheadY - (Foe->Y - U.Y) * AheadX) / Ahead, -0.4 * Ahead, 0.4 * Ahead);
				}
			}
			WantX = Mx / Sum + AheadX + (Ahead > 0.0 ? Side / Sum * AheadY / Ahead : 0.0);
			WantY = My / Sum + AheadY - (Ahead > 0.0 ? Side / Sum * AheadX / Ahead : 0.0);
			bPlaced = true;
		}
		if (!bPlaced) return;
		// Eased there, as a crane goes: never a jump, and no faster than the eye can follow.
		const double Rate = bAsked ? Set.AskedEase : Set.Ease, Quickest = bAsked ? Set.AskedFastest : Set.Fastest, Hardest = bAsked ? Set.AskedPush : Set.Push;
		double Left = std::clamp(Real, 0.0, 0.25);
		while (Left > 1e-9)
		{
			const double Dt = std::min(Left, 1.0 / 120.0);
			Left -= Dt;
			double Ax = (WantX - X) * Rate * Rate - 2.0 * Rate * Vx, Ay = (WantY - Y) * Rate * Rate - 2.0 * Rate * Vy;
			const double Pushed = std::hypot(Ax, Ay);
			if (Pushed > Hardest)
			{
				Ax *= Hardest / Pushed;
				Ay *= Hardest / Pushed;
			}
			Vx += Ax * Dt;
			Vy += Ay * Dt;
			const double Speed = std::hypot(Vx, Vy);
			if (Speed > Quickest)
			{
				Vx *= Quickest / Speed;
				Vy *= Quickest / Speed;
			}
			X += Vx * Dt;
			Y += Vy * Dt;
		}
		// (there: from now on it goes with the unit at its own pace)
		if (bAsked && With && std::hypot(WantX - X, WantY - Y) < 5.0) bAsked = false;
	}

	bool Keeper::Place(double& OutX, double& OutY) const
	{
		if (!bOn || !bPlaced) return false;
		OutX = X;
		OutY = Y;
		return true;
	}
}
