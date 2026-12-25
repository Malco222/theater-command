#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

/**
 * ---- (release 2, tc.Map.RiverMouths; the fault M8 of the MacBook Air's pictures of 25 December 2026: the Salado stopped in
 * a field short of the sea, and the Uruguay was drawn on dry land beside its own estuary)
 *
 * The rules give a river a score of points, and the last of them is not always at the water: some lie a unit or two short
 * of the shore, some short of the river they run into, and one great river's last leg is ruled past its own estuary. Where
 * such a river ought to end is worked out here. No engine in it: its cloud test is Tools/river_mouths.
 */
namespace TheaterRiverMouths
{
	struct FSpot
	{
		double X = 0.0, Y = 0.0;
	};
	inline double Apart(const FSpot& A, const FSpot& B) { return std::hypot(A.X - B.X, A.Y - B.Y); }

	/** How far off the shore a river's end may lie and still be carried on to it; and how far off a river it runs into: one that is only near, one the rules name. */
	constexpr double ShoreReach = 14.0, RiverReach = 18.0, NamedReach = 110.0;

	/** The Uruguay below Concepcion: its estuary's middle, as the chart draws its two shores, down to where it opens into the Plate. */
	inline const std::vector<FSpot>& UruguayWater()
	{
		static const std::vector<FSpot> Water = { { -1213.4, 4156.5 }, { -1212.3, 4166.0 }, { -1211.4, 4173.2 }, { -1214.4, 4180.0 }, { -1218.2, 4182.0 }, { -1219.6, 4191.0 }, { -1221.0, 4203.0 }, { -1220.4, 4209.5 }, { -1219.2, 4214.5 }, { -1217.6, 4220.5 } };
		return Water;
	}

	/** How near the straight line from A to B comes to a place, and where. */
	inline double OffLine(const FSpot& A, const FSpot& B, const FSpot& From, FSpot& Out)
	{
		const double DX = B.X - A.X, DY = B.Y - A.Y, Long = DX * DX + DY * DY;
		const double T = Long > 0.0 ? std::clamp(((From.X - A.X) * DX + (From.Y - A.Y) * DY) / Long, 0.0, 1.0) : 0.0;
		Out = { A.X + T * DX, A.Y + T * DY };
		return Apart(Out, From);
	}

	/** The point of a course nearest a place, anywhere along it: how far off it lies. */
	inline double Nearest(const std::vector<FSpot>& Course, const FSpot& From, FSpot& Out)
	{
		double Best = 1.0e9;
		for (size_t K = 0; K + 1 < Course.size(); ++K)
		{
			FSpot On;
			const double Off = OffLine(Course[K], Course[K + 1], From, On);
			if (Off < Best)
			{
				Best = Off;
				Out = On;
			}
		}
		return Best;
	}

	/** Whether the straight way from a river's end to a place runs through a town the river did not come near before: within four units of its middle. */
	inline bool ThroughTown(const FSpot& End, const FSpot& To, const std::vector<FSpot>& Towns)
	{
		for (const FSpot& Town : Towns)
		{
			FSpot On;
			const double Off = OffLine(End, To, Town, On);
			if (Off < 4.0 && Off < Apart(End, Town) - 0.5)
			{
				return true;
			}
		}
		return false;
	}

	/** Where on another river's course a river is best carried on to: the nearest place whose way there runs through no town, or else the nearest. */
	inline double OntoRiver(const std::vector<FSpot>& Other, const FSpot& End, const std::vector<FSpot>& Towns, FSpot& Out)
	{
		const double Off = Nearest(Other, End, Out);
		if (Off >= 30.0 || !ThroughTown(End, Out, Towns))
		{
			return Off;
		}
		double Best = 2.0 * Off + 6.0;
		bool bFound = false;
		for (size_t K = 0; K + 1 < Other.size(); ++K)
		{
			const FSpot &A = Other[K], &B = Other[K + 1];
			const int Steps = static_cast<int>(std::ceil(Apart(A, B) / 1.5));
			for (int Step = 0; Step <= Steps; ++Step)
			{
				const double T = Steps > 0 ? static_cast<double>(Step) / Steps : 0.0;
				const FSpot At{ A.X + (B.X - A.X) * T, A.Y + (B.Y - A.Y) * T };
				if (Apart(At, End) < Best && !ThroughTown(End, At, Towns))
				{
					Best = Apart(At, End);
					Out = At;
					bFound = true;
				}
			}
		}
		return bFound ? Best : Off;
	}

	/**
	 * The water nearest a river's end, a little rather ahead of it than behind: how far off, or 1e9 where there is none in
	 * Reach. Out is where the river meets it. A pool less than two units across is not water, and a way through a town counts
	 * for five units more.
	 */
	template <class Wet>
	double ToWater(const std::vector<FSpot>& Course, double Reach, const std::vector<FSpot>& Towns, Wet&& IsWet, FSpot& Out)
	{
		const FSpot End = Course.back(), Before = Course[Course.size() - 2];
		const double Ahead = std::atan2(End.Y - Before.Y, End.X - Before.X);
		double Best = 1.0e9, Far = 1.0e9;
		for (double Off = 0.5; Off <= Reach && 0.8 * Off < Best; Off += 0.5)
		{
			for (int Way = 0; Way < 24; ++Way)
			{
				// (straight ahead first, then to each side by turns)
				const double Turn = ((Way + 1) / 2) * (Way % 2 ? 1.0 : -1.0) * 3.14159265358979 / 12.0, Cost = Off * (1.15 - 0.35 * std::cos(Turn));
				if (Cost >= Best)
				{
					continue;
				}
				const double DX = std::cos(Ahead + Turn), DY = std::sin(Ahead + Turn);
				const FSpot At{ End.X + DX * Off, End.Y + DY * Off };
				if (IsWet(At.X, At.Y) && IsWet(At.X + DX * 2.0, At.Y + DY * 2.0))
				{
					const double Whole = Cost + (ThroughTown(End, At, Towns) ? 5.0 : 0.0);
					if (Whole < Best)
					{
						Best = Whole;
						Far = Off;
						Out = At;
					}
				}
			}
		}
		return Far;
	}

	/** Carries a course on from its end to a place: straight where that is near, in long easy bends where it is far. */
	inline void CarryOn(std::vector<FSpot>& Course, const FSpot& To, int Seed)
	{
		const FSpot End = Course.back();
		const double Long = Apart(End, To);
		if (Long < 0.05)
		{
			return;
		}
		const double DX = (To.X - End.X) / Long, DY = (To.Y - End.Y) / Long, Side = Seed % 2 ? 1.0 : -1.0;
		const int Parts = static_cast<int>(std::ceil(Long / 9.0));
		for (int Part = 1; Part < Parts; ++Part)
		{
			const double T = static_cast<double>(Part) / Parts;
			const double Aside = Side * std::min(0.07 * Long, 5.0) * std::sin(3.14159265358979 * T) * (std::sin(T * 9.0 + Seed) + 0.6 * std::sin(T * 4.0 + 1.0));
			Course.push_back({ End.X + DX * Long * T - DY * Aside, End.Y + DY * Long * T + DX * Aside });
		}
		Course.push_back(To);
	}

	/** Puts a river's last leg into its own water: from where it comes to the water's head on. False, and nothing changed, where it comes nowhere near. */
	inline bool IntoWater(std::vector<FSpot>& Course, const std::vector<FSpot>& Water)
	{
		size_t Last = Course.size();
		for (size_t K = 0; K < Course.size(); ++K)
		{
			if (Apart(Course[K], Water.front()) < 6.0)
			{
				Last = K;
			}
		}
		if (Last == Course.size() || Last == 0)
		{
			return false;
		}
		Course.resize(Last + 1);
		Course.insert(Course.end(), Water.begin(), Water.end());
		return true;
	}

	/** How broad a river still is, as a share, that far short of an end with no water at it: it sinks into the ground over its last twenty units. */
	inline double Sinks(double Short)
	{
		const double T = std::clamp(Short / 20.0, 0.0, 1.0);
		return 0.16 + 0.84 * T * T * (3.0 - 2.0 * T);
	}
}
