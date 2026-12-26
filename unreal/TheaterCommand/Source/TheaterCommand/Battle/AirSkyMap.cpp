#include "Battle/AirSkyMap.h"

#include <algorithm>
#include <cmath>

namespace AirSkyMap
{
	namespace
	{
		// Room round what has to be seen: a mark is 13 units wide with a nose of 12, and the target's name stands at the foot.
		constexpr double Side = 16.0, Head = 12.0, Foot = 20.0;
		// Seconds in which the map comes two thirds of the way to where it is wanted.
		constexpr double Slow = 0.8;

		/** What has to be seen: across the raid's way from Low to High, along it from From to To. */
		struct Bounds
		{
			double Low = 0.0, High = 0.0, From = 0.0, To = 0.0;
			bool bAny = false;

			void Add(const Spot& At, double R)
			{
				Low = bAny ? std::min(Low, At.X - R) : At.X - R;
				High = bAny ? std::max(High, At.X + R) : At.X + R;
				From = bAny ? std::min(From, At.Y - R) : At.Y - R;
				To = bAny ? std::max(To, At.Y + R) : At.Y + R;
				bAny = true;
			}
		};

		/** The scale at which it fits with that room, from the whole board's to Closest times it. */
		double ScaleOf(const Bounds& Seen, const Frame& All)
		{
			const double Fits = std::min((All.W - 2.0 * Side) / std::max(Seen.To - Seen.From, 1.0), (All.H - Head - Foot) / std::max(Seen.High - Seen.Low, 1.0));
			return std::clamp(Fits, All.Scale, All.Scale * Closest);
		}

		/** Held on the board: not past its ends, nor farther to either side than the whole map shows. */
		void Hold(Frame& F, const Frame& All)
		{
			const double Long = All.W / All.Scale, Across = All.H / All.Scale, Seen = F.W / F.Scale, Deep = F.H / F.Scale;
			F.Left = std::clamp(F.Left, All.Left, All.Left + std::max(Long - Seen, 0.0));
			const double Off = std::max(Across - Deep, 0.0) * 0.5;
			F.Middle = std::clamp(F.Middle, All.Middle - Off, All.Middle + Off);
		}
	}

	Frame Whole(double X, double Y, double W, double H, double Long, double TargetX)
	{
		Frame F;
		F.X = X;
		F.Y = Y;
		F.W = W;
		F.H = H;
		F.Scale = W / std::max(Long, 1000.0);
		F.Left = 0.0;
		F.Middle = TargetX;
		return F;
	}

	Frame Fit(const Frame& All, const std::vector<Formation>& Sky, const Spot& Target, double TargetR, Aim& Now)
	{
		if (All.Scale <= 0.0)
		{
			return All;
		}
		// Who is in the fight: a formation with one of the other side's near it.
		const double Reach = Now.bFight ? FightStill : FightNear;
		Bounds Fight, Everyone;
		for (const Formation& Each : Sky)
		{
			if (!std::isfinite(Each.At.X) || !std::isfinite(Each.At.Y))
			{
				continue;
			}
			Everyone.Add(Each.At, 0.0);
			for (const Formation& Other : Sky)
			{
				if (Other.bMine != Each.bMine && std::hypot(Other.At.X - Each.At.X, Other.At.Y - Each.At.Y) < Reach)
				{
					Fight.Add(Each.At, 0.0);
					break;
				}
			}
		}
		if (!Everyone.bAny)
		{
			Now = Aim();
			return All;
		}
		Now.bFight = Fight.bAny;
		Bounds Seen = Now.bFight ? Fight : Everyone;
		Bounds With = Seen;
		With.Add(Target, TargetR);
		// (the target stands on the map of a fight as long as the fight can still be read beside it)
		Now.bTarget = !Now.bFight || ScaleOf(With, All) >= All.Scale * (Now.bTarget ? 2.2 : 2.7);
		if (Now.bTarget)
		{
			Seen = With;
		}
		Frame F = All;
		F.Scale = ScaleOf(Seen, All);
		F.Left = (Seen.From + Seen.To) * 0.5 - All.W * 0.5 / F.Scale;
		// (the room at the foot is the greater, so what is seen stands a little over the middle)
		F.Middle = (Seen.Low + Seen.High) * 0.5 + (Foot - Head) * 0.5 / F.Scale;
		Hold(F, All);
		return F;
	}

	Frame Ease(const Frame& Now, const Frame& Want, double Dt)
	{
		if (Now.W <= 0.0 || Now.Scale <= 0.0 || Want.Scale <= 0.0)
		{
			return Want;
		}
		const double Share = 1.0 - std::exp(-std::max(Dt, 0.0) / Slow);
		Frame F = Want;
		F.Scale = Now.Scale * std::pow(Want.Scale / Now.Scale, Share);
		// (the board's place at the middle of the map moves with the scale, so that the target keeps its line)
		const double Was = Now.Left + Now.W * 0.5 / Now.Scale, Will = Want.Left + Want.W * 0.5 / Want.Scale;
		const double Done = std::abs(Want.Scale - Now.Scale) > Now.Scale * 1.0e-6 ? (1.0 / Now.Scale - 1.0 / F.Scale) / (1.0 / Now.Scale - 1.0 / Want.Scale) : Share;
		F.Left = Was + (Will - Was) * Done - F.W * 0.5 / F.Scale;
		F.Middle = Now.Middle + (Want.Middle - Now.Middle) * Done;
		return Alike(F, Want) ? Want : F;
	}

	bool Alike(const Frame& A, const Frame& B)
	{
		if (A.Scale <= 0.0 || B.Scale <= 0.0)
		{
			return A.Scale == B.Scale;
		}
		// (the two ends of the map, and its head and foot)
		const double End = B.Left + B.W / B.Scale, Deep = B.H * 0.5 / B.Scale;
		return std::abs((B.Left - A.Left) * A.Scale) < 0.5 && std::abs((End - A.Left) * A.Scale - A.W) < 0.5
			&& std::abs((B.Middle - Deep - A.Middle) * A.Scale + A.H * 0.5) < 0.5 && std::abs((B.Middle + Deep - A.Middle) * A.Scale - A.H * 0.5) < 0.5;
	}
}
