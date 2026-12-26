#pragma once

#include "Battle/ShipTorn.h"

#include <algorithm>
#include <cmath>
#include <string>

/**
 * How a ship goes down (Battle/SEA-GRAND.md, "To her very end"): where her hull lies, from the clock alone. No engine in it: the
 * stage (AAirStage::MoveShip) lays her by it, the film camera (Battle/SeaDirector) knows by it when she will rear up, roll over or
 * slide under, and the cloud's drawings pose her by it. A ship torn in two by her magazine is ShipTorn's.
 */
namespace ShipEnd
{
	using ShipTorn::Ease;
	inline double EaseIn(double X) { X = std::clamp(X, 0.0, 1.0); return X * X; }

	/** What the stage knows of her end: her hull, and what her look (Battle/Fates) asked for. */
	struct Hers
	{
		std::string How;       // settle, sink, capsize, explode, burn, break
		double Side = 1.0;     // the side she lists to, 1 or -1
		double Down = 0.0;     // sink: which end goes first (1 her bow, -1 her stern, a little of either: on an even keel); explode: -1 the after magazine
		double Roll = -1.0;    // settle: how far she lists, degrees (below 0: not said)
		double Beam = 20.0, High = 30.0;
		bool bHarbour = false;
		bool bTorn = false;    // explode: in two parts (ShipTorn)
		bool bFlat = false;    // a flight deck: her side is higher than other ships'
	};
	struct Pose
	{
		double Depth = 0.0;    // metres: how far she has settled
		double Pitch = 0.0;    // degrees, plus: her bow down
		double Roll = 0.0;     // degrees, toward Side by its sign
		double Break = 0.0;    // degrees: how far each half of a ship broken amidships lifts its own end
	};

	/** T: seconds since her end began, at her end's own pace. */
	inline Pose Lies(const Hers& Is, double T)
	{
		Pose P;
		// How deep she settles in harbour: decks awash on the bottom, as at Battleship Row (about 12 m of water).
		const double Settle = std::min(Is.High * 0.3, 11.0), Under = Is.High + 40.0;
		if (Is.How == "settle")
		{
			P.Depth = Settle * Ease(T / 45.0);
			P.Roll = (Is.Roll >= 0.0 ? std::min(Is.Roll, 25.0) : 7.0) * Is.Side * Ease(T / 45.0);
			P.Pitch = 1.5 * Ease(T / 45.0);
		}
		else if (Is.How == "sink")
		{
			P.Pitch = 14.0 * Is.Down * Ease(T / 35.0);
			P.Roll = 5.0 * Is.Side * Ease(T / 35.0);
			P.Depth = Under * EaseIn(T / 70.0);
		}
		else if (Is.How == "capsize")
		{
			P.Roll = (Is.bHarbour ? 150.0 : 165.0) * Is.Side * Ease(T / 28.0);
			P.Depth = Is.Beam * 0.25 * Ease(T / 28.0);
			if (!Is.bHarbour) P.Depth += Under * EaseIn((T - 28.0) / 60.0);
		}
		else if (Is.How == "explode" && Is.bTorn)
		{
			// (ShipTorn; Depth is only how she is told to be under)
			P.Depth = T >= ShipTorn::Seconds ? Is.High + 30.0 : 0.0;
		}
		else if (Is.How == "explode")
		{
			// (the forward magazine: she goes down by the bow; the after one, by the stern)
			P.Pitch = (Is.bHarbour ? 5.0 : 20.0) * (Is.Down < 0.0 ? -1.0 : 1.0) * Ease(T / (Is.bHarbour ? 14.0 : 20.0));
			P.Depth = Is.bHarbour ? Settle * 1.1 * Ease(T / 14.0) : Under * EaseIn(T / 30.0);
		}
		else if (Is.How == "burn")
		{
			P.Roll = 4.0 * Is.Side * Ease(T / 80.0);
			P.Depth = (Is.bHarbour ? 2.5 : 1.5) * Ease(T / 200.0);
		}
		else if (Is.How == "break")
		{
			P.Break = (Is.bHarbour ? 12.0 : 28.0) * Ease(T / 25.0);
			P.Depth = Is.bHarbour ? 6.0 * Ease(T / 20.0) : (Is.High + 30.0) * EaseIn(T / 40.0);
		}
		return P;
	}

	/** How high her side stands over the water X metres ahead of her middle, afloat: measured on the finer ships' models (a
	 * destroyer 4.5 m aft and 8.5 at her stem, a battleship 8.5 and 11); a carrier's flight deck all along; upside down, her keel. */
	inline double Boards(const Hers& Is, double Long, double X)
	{
		if (Is.How == "capsize") return 0.03 * Long;
		if (Is.bFlat) return 0.074 * Long;
		const double Aft = 0.6 + 0.033 * Long, Stem = 6.5 + 0.017 * Long;
		return Aft + std::max(Stem - Aft, 0.0) * std::clamp(2.0 * X / std::max(Long, 1.0), 0.0, 1.0);
	}

	/** The stretch of her that still stands over the sea, in metres ahead of her middle: from its after end to its fore end.
	 * False: she is under. */
	inline bool Shows(const Hers& Is, double T, double Long, double& Aft, double& Fore)
	{
		const Pose P = Lies(Is, T);
		const double Deg = 0.017453292519943295;
		bool bAny = false;
		for (int I = -10; I <= 10; ++I)
		{
			const double X = 0.05 * I * Long, Lifts = P.Break > 0.0 ? std::fabs(X) * std::sin(P.Break * Deg) : -X * std::sin(P.Pitch * Deg);
			if (P.Depth > Lifts + Boards(Is, Long, X)) continue;
			if (!bAny) Aft = X;
			Fore = X;
			bAny = true;
		}
		return bAny;
	}

	/** When the last of her hull goes under, in her end's own seconds (masts stand over the water a little longer); Long: metres.
	 * For the ends that go to the bottom; 1e9 for one that does not. */
	inline double Under(const Hers& Is, double Long)
	{
		if (Is.How == "explode" && Is.bTorn) return ShipTorn::Seconds;
		double Aft = 0.0, Fore = 0.0;
		for (double T = 5.0; T < 120.0; T += 0.5)
			if (!Shows(Is, T, Long, Aft, Fore)) return T;
		return 1.0e9;
	}

	/** How long a man can keep his feet on her deck as she rolls over, in her end's own seconds: from then on it is a wall, and who is
	 * to be seen leaving her has left her. 1e9 for one that goes down more or less upright. */
	inline double Stands(const Hers& Is)
	{
		if (Is.How != "capsize") return 1.0e9;
		double T = 0.0;
		while (T < 28.0 && std::fabs(Lies(Is, T).Roll) < 60.0) T += 0.25;
		return T;
	}

	/** Her last breath: as the sea closes over her the air left in her comes up in one great boil of white water, over the end that
	 * goes last. When (it breaks out while the last of her still shows, and stands high once she is gone), and how far from her
	 * middle, a share of her length (toward her bow above 0). */
	struct Air
	{
		double At = 1.0e9, Where = 0.0;
	};
	inline Air LastAir(const Hers& Is, double Long)
	{
		Air Out;
		Out.At = Under(Is, Long) - 2.5;
		double Aft = 0.0, Fore = 0.0;
		if (!(Is.How == "explode" && Is.bTorn) && Out.At < 1.0e8 && Shows(Is, Out.At, Long, Aft, Fore)) Out.Where = 0.4 * (Aft + Fore) / std::max(Long, 1.0);
		return Out;
	}

	/** Her oil burns on the water beside her, not over her, where the camera stays with her until she is under: down the wind of her,
	 * where a slick drifts. On which side of her that is, 1 her right and -1 her left (radians, clockwise from north). */
	inline double OilSide(double Heading, double WindFrom) { return std::sin(WindFrom - Heading) > 0.0 ? -1.0 : 1.0; }
	/** How far off to that side the middle of it lies, metres from amidships, for a slick that lies along her and is HalfWide
	 * metres broad each way: clear of her side by a little more than the flames lean and roll. */
	inline double OilOff(double Beam, double Long, double HalfWide) { return 0.5 * Beam + HalfWide + 6.0 + 0.05 * Long; }

	/** What of it is worth a picture, in her end's own seconds: from when, and until when. */
	struct Act
	{
		double From = 0.0, To = 0.0;
		bool bLast = false; // the sea closes over her in it: where there is no time for all of it, its beginning is left out
	};
	/** The last of a ship at sea, one act or, for a great ship, two; how many (0: she burns on, or settles, and there is none). */
	inline int Acts(const Hers& Is, double Long, bool bGreat, Act (&Out)[2])
	{
		if (Is.bHarbour) return 0;
		const double Gone = Under(Is, Long);
		// (one end is high out of the water by then, and she slides under it: until the sea has closed over her)
		if (Is.How == "sink")
		{
			// (on an even keel she is gone too soon for two)
			if (!bGreat || Gone < 31.0) { Out[0] = { std::max(Gone - 13.0, 0.0), Gone + (bGreat ? 4.5 : 3.5), true }; return 1; }
			Out[0] = { Gone - 28.0, Gone - 15.0 };
			Out[1] = { Gone - 12.0, Gone + 4.5, true };
			return 2;
		}
		// (from a list a man could still stand on, over her beam ends, to her keel; and a great one's keel as the sea takes it)
		if (Is.How == "capsize")
		{
			Out[0] = { 7.0, 23.0 };
			if (!bGreat || Gone > 200.0) return 1;
			Out[1] = { Gone - 11.0, Gone + 4.5, true };
			return 2;
		}
		if (Is.How == "explode")
		{
			if (!Is.bTorn) { Out[0] = { Gone - 12.0, Gone + 3.5, true }; return 1; }
			// (her short part stands on its torn end and goes; then the long one)
			Out[0] = { 11.0, 25.0 };
			if (!bGreat) return 1;
			Out[1] = { 27.0, 42.0 };
			return 2;
		}
		if (Is.How == "break") { Out[0] = { std::max(Gone - 14.0, 7.0), Gone + 3.5, true }; return 1; }
		return 0;
	}
}
