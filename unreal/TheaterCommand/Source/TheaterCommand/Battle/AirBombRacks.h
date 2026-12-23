#pragma once

#include "Battle/AirBombs.h"

/**
 * The load still hanging in an aircraft, as the real bombs that will fall from it (release 2, 22 December 2026; Brian,
 * 16 December: "make the bombs look realistic"; the row "flyBombLook", AIR-SCENE.md item 106). Before this the doors
 * opened on the modeller's plain bars, and real bombs (Battle/AirBombs.h) then fell out from among them.
 *
 * One law for every aircraft file, from what the file itself says: where its part "bombs" (or "torpedo") hangs, where
 * its bay doors are, and its own skin. No table of aircraft: a new file with those parts gets it with no more code.
 *
 * - A bay (bay.port and bay.starboard): two racks, one either side of the middle line (one, on the line, where the
 *   file's own load is a single file of bombs), the bombs lying nose forward, one above another; or standing nose up in
 *   cells, for an aircraft that carried them so (LoadFor's bTailFirst). As many as the flight core lets go (BombsOf),
 *   each at its own station, the lowest leaving first, since none can fall through the one under it. A modelled bay is
 *   often lower than the real one, closed over by the wing's skin: the racks go on up inside her as the real ones did,
 *   and a bomb wholly above that roof cannot be seen, so it is not drawn until it falls out past it.
 * - Slung outside (no doors): the real store where the file has its own, as it is tilted, its back held up where the
 *   file's was, and never up inside her belly; two or more side by side.
 *
 * Plain C++ (Tools/air_show/air_bombs_test.cpp measures it on every file; Tools/bomb_look.py draws it). Its frame is the
 * flight core's for an aircraft: X forward, Y to her right, Z up, metres.
 */
namespace AirBombs
{
	using Making::V3;

	/** An aircraft's skin, her doors and her load left out of it: points (x, y, z) and triangles. */
	struct Skin
	{
		std::vector<double> Points;
		std::vector<int> Triangles;
	};

	/** Where one hangs: its middle, how far its nose is up (radians), and whether any of it can be seen from under her. */
	struct Station
	{
		V3 At;
		double NoseUp = 0.0;
		bool bSeen = true;
	};

	/** What the file says of a bay: the box its own load fills, and the box of its two doors, shut. */
	struct Room
	{
		V3 LoadLo, LoadHi, DoorLo, DoorHi;
	};

	/** A file's part is one store slung under her (longer than it is wide), not a row of rockets along her wings. */
	inline bool OneStore(double Long, double Wide) { return Long >= 0.3 && Wide <= 0.6 * Long; }

	/** The room a kind needs across, fins and all, as it hangs (its fins an X: a box fin's flats, not its corners). */
	inline double AcrossOf(const Plan& P)
	{
		const bool bRound = P.Kind == Tail::Drum || P.Kind == Tail::Ring;
		return std::max(P.Body, bRound ? 2.0 * P.FinReach : std::sqrt(2.0) * P.FinReach);
	}

	/** The skin's triangles that lie over or under a box on the plan. */
	inline std::vector<int> Over(const Skin& S, double X0, double X1, double Y0, double Y1)
	{
		std::vector<int> Out;
		const size_t Points = S.Points.size() / 3;
		for (size_t K = 0; K + 2 < S.Triangles.size(); K += 3)
		{
			double LoX = 1.0e9, HiX = -1.0e9, LoY = 1.0e9, HiY = -1.0e9;
			bool bWhole = true;
			for (size_t C = 0; C < 3; ++C)
			{
				const int At = S.Triangles[K + C];
				if (At < 0 || static_cast<size_t>(At) >= Points)
				{
					bWhole = false;
					break;
				}
				const double X = S.Points[static_cast<size_t>(At) * 3], Y = S.Points[static_cast<size_t>(At) * 3 + 1];
				LoX = std::min(LoX, X);
				HiX = std::max(HiX, X);
				LoY = std::min(LoY, Y);
				HiY = std::max(HiY, Y);
			}
			if (bWhole && HiX >= X0 && LoX <= X1 && HiY >= Y0 && LoY <= Y1) Out.insert(Out.end(), { S.Triangles[K], S.Triangles[K + 1], S.Triangles[K + 2] });
		}
		return Out;
	}

	/** Straight up from (X, Y, From): the first skin met, and the last (1e9 and -1e9: none). */
	inline std::pair<double, double> Above(const Skin& S, const std::vector<int>& Triangles, double X, double Y, double From)
	{
		std::pair<double, double> Out(1.0e9, -1.0e9);
		const auto P = [&S](int K) { return V3{ S.Points[static_cast<size_t>(K) * 3], S.Points[static_cast<size_t>(K) * 3 + 1], S.Points[static_cast<size_t>(K) * 3 + 2] }; };
		for (size_t K = 0; K + 2 < Triangles.size(); K += 3)
		{
			const V3 A = P(Triangles[K]), B = P(Triangles[K + 1]), C = P(Triangles[K + 2]);
			const double Area = (B.X - A.X) * (C.Y - A.Y) - (C.X - A.X) * (B.Y - A.Y);
			if (std::abs(Area) < 1.0e-12) continue;
			const double U = ((X - A.X) * (C.Y - A.Y) - (C.X - A.X) * (Y - A.Y)) / Area;
			const double V = ((B.X - A.X) * (Y - A.Y) - (X - A.X) * (B.Y - A.Y)) / Area;
			if (U < 0.0 || V < 0.0 || U + V > 1.0) continue;
			const double Z = A.Z + U * (B.Z - A.Z) + V * (C.Z - A.Z);
			if (Z < From) continue;
			Out.first = std::min(Out.first, Z);
			Out.second = std::max(Out.second, Z);
		}
		return Out;
	}

	/**
	 * Where each of a bay's Count bombs hangs, the first to leave first. bNoseUp: stood on their tails in cells.
	 */
	inline std::vector<Station> HangInBay(const Plan& P, int Count, bool bNoseUp, const Room& R, const Skin& S)
	{
		std::vector<Station> Out;
		if (Count < 1) return Out;
		const double Across = AcrossOf(P);
		const double Along = bNoseUp ? Across : P.Long, High = bNoseUp ? P.Long : Across;
		const double Length = R.DoorHi.X - R.DoorLo.X, Width = R.DoorHi.Y - R.DoorLo.Y;
		// (one file of bombs where the file's own load is one, or where two bodies cannot pass her doors side by side)
		const int Racks = Count > 1 && R.LoadHi.Y - R.LoadLo.Y >= 1.4 * P.Body && Width >= 2.0 * P.Body ? 2 : 1;
		const int Fit = std::max(1, static_cast<int>(std::floor((Length + 0.03) / Along)));
		const int Rows = std::min(Fit, (Count + Racks - 1) / Racks);
		const double Cell = std::min(Length / Rows, Along + 0.4);
		// (a tail wider than its body: each beside or over a neighbour set a tail's length fore or aft of it, so that the
		// boxes lie past one another and the bombs hang closer, where her bay is long enough)
		const double Step = P.Shroud + 0.03;
		const bool bStep = !bNoseUp && Across - P.Body > 0.03 && (Rows > 1 ? Cell : Length) - P.Long >= Step;
		// (either side of the catwalk: as far out as her doors and the file's own load go, never into one another)
		const double Half = Racks < 2 ? 0.0
			: std::max(0.5 * (bStep ? 0.5 * (P.Body + Across) : Across) + 0.005, std::min({ 0.25 * Width, 0.5 * (Width - Across), 0.5 * (R.LoadHi.Y - R.LoadLo.Y - P.Body) }));
		double MidX = 0.5 * (R.LoadLo.X + R.LoadHi.X);
		{
			// (the whole of them between her doors' ends)
			const double Reach = 0.5 * (Cell * (Rows - 1) + Along + (bStep ? Step : 0.0));
			const double Lo = R.DoorLo.X + Reach, Hi = R.DoorHi.X - Reach;
			MidX = Lo <= Hi ? std::clamp(MidX, Lo, Hi) : 0.5 * (R.DoorLo.X + R.DoorHi.X);
		}
		const double MidY = 0.5 * (R.DoorLo.Y + R.DoorHi.Y);
		// (a lug's height of daylight between one and the next above it)
		const double Pitch = bNoseUp ? High + 0.03 : bStep && 2.0 * Half >= Across ? 0.5 * (P.Body + Across) + 0.03 : Across + 0.03;
		const std::vector<int> Near = Over(S, R.DoorLo.X, R.DoorHi.X, R.DoorLo.Y, R.DoorHi.Y);
		const double Floor = R.DoorHi.Z + 0.05;
		for (int K = 0; K < Count; ++K)
		{
			const int Tier = K / (Rows * Racks), Row = (K % (Rows * Racks)) / Racks, Rack = K % Racks;
			Station One;
			One.NoseUp = bNoseUp ? 0.5 * Making::Pi : 0.0;
			One.At.X = MidX + (0.5 * (Rows - 1) - Row) * Cell + (bStep ? ((Tier + Rack) % 2 ? -0.5 : 0.5) * Step : 0.0);
			One.At.Y = MidY + (Racks < 2 ? 0.0 : Rack == 0 ? -Half : Half);
			One.At.Z = Floor + 0.5 * High + Tier * Pitch;
			// (inside her back, however many the racks must hold: past it they are out of sight in any case)
			const double Top = Above(S, Near, One.At.X, One.At.Y, Floor).second;
			if (Top > Floor) One.At.Z = std::max(Floor + 0.5 * High, std::min(One.At.Z, Top - 0.06 - 0.5 * High));
			// (seen: some of its underside below the first skin over it)
			const double Under = One.At.Z - (bNoseUp ? 0.5 * P.Long : 0.5 * P.Body);
			One.bSeen = false;
			for (int At = -1; At <= 1; ++At)
			{
				One.bSeen = One.bSeen || Above(S, Near, One.At.X + At * 0.3 * Along, One.At.Y, R.DoorLo.Z - 0.05).first > Under + 0.03;
			}
			Out.push_back(One);
		}
		return Out;
	}

	/**
	 * Where a store slung under her hangs, from the points of the file's own (Part, x, y, z each), Count of them side by
	 * side. None where the file's part is no single store under her (a row of rockets along her wings): that stays as the
	 * file has it.
	 */
	inline std::vector<Station> HangOutside(const Kind& Real, int Count, const std::vector<double>& Part, const Skin& S)
	{
		std::vector<Station> Out;
		const size_t Points = Part.size() / 3;
		if (Points < 8 || Count < 1) return Out;
		const Plan& P = Real.Is;
		double Lo[3] = { 1.0e9, 1.0e9, 1.0e9 }, Hi[3] = { -1.0e9, -1.0e9, -1.0e9 }, MeanX = 0.0, MeanZ = 0.0;
		for (size_t K = 0; K < Points; ++K)
		{
			for (size_t C = 0; C < 3; ++C)
			{
				Lo[C] = std::min(Lo[C], Part[K * 3 + C]);
				Hi[C] = std::max(Hi[C], Part[K * 3 + C]);
			}
			MeanX += Part[K * 3] / static_cast<double>(Points);
			MeanZ += Part[K * 3 + 2] / static_cast<double>(Points);
		}
		const double Long = Hi[0] - Lo[0];
		if (!OneStore(Long, Hi[1] - Lo[1])) return Out;
		// (its long axis: a turned shape's points lie evenly round it, so the line through them all is it; and its body's
		// half width, clear of its tail)
		double Xx = 0.0, Xz = 0.0, Body = 0.0;
		const double MidY = 0.5 * (Lo[1] + Hi[1]);
		for (size_t K = 0; K < Points; ++K)
		{
			const double X = Part[K * 3] - MeanX;
			Xx += X * X;
			Xz += X * (Part[K * 3 + 2] - MeanZ);
			if (Part[K * 3] > Lo[0] + 0.4 * Long) Body = std::max(Body, std::abs(Part[K * 3 + 1] - MidY));
		}
		const double Slope = std::clamp(Xx > 1.0e-9 ? Xz / Xx : 0.0, -0.3, 0.3);
		const double MidX = 0.5 * (Lo[0] + Hi[0]);
		const double Apart = AcrossOf(P) + 0.05;
		for (int K = 0; K < Count; ++K)
		{
			Station One;
			One.NoseUp = std::atan(Slope);
			One.At = { MidX, MidY + (K - 0.5 * (Count - 1)) * Apart, MeanZ + Slope * (MidX - MeanX) + Body - 0.5 * P.Body };
			// (a bomb's fins clear of her belly: let down by as much as they would stand in it, a hand's breadth at most.
			// A torpedo is left as the file sets it: some were carried half inside)
			if (!P.bTorpedo)
			{
				const double Reach = std::max(P.FinReach, 0.5 * P.Body);
				const std::vector<int> Near = Over(S, MidX - 0.6 * P.Long, MidX + 0.6 * P.Long, One.At.Y - Reach, One.At.Y + Reach);
				double Down = 0.0;
				for (int At = 0; At < Real.Far.Count(); ++At)
				{
					const V3 Of = Making::PointOf(Real.Far, At);
					if (Of.Z <= 0.0) continue;
					const double Belly = Above(S, Near, One.At.X + Of.X, One.At.Y + Of.Y, One.At.Z - 0.5 * P.Body).first;
					if (Belly < 1.0e8) Down = std::max(Down, One.At.Z + Of.Z + Slope * Of.X + 0.01 - Belly);
				}
				One.At.Z -= std::min(Down, 0.12);
			}
			Out.push_back(One);
		}
		return Out;
	}

	/** A hanging load as one shape: its bombs in the order they leave, bomb K's points from First[K] to First[K + 1]. */
	struct HungLoad
	{
		Shape Is;
		std::vector<int> First;
		std::vector<Station> At;
		int Seen = 0;
		/** Of the lighter shape: too many to draw the fine one of each. */
		bool bLighter = false;
	};

	/** The most triangles a hanging load is drawn with: past it, each bomb is its lighter shape. */
	inline constexpr int HungMostTriangles = 6200;

	inline HungLoad HangUp(const Kind& Real, const std::vector<Station>& Stations)
	{
		HungLoad Out;
		Out.At = Stations;
		for (const Station& Each : Stations) Out.Seen += Each.bSeen ? 1 : 0;
		Out.bLighter = Out.Seen * static_cast<int>(Real.Near.Triangles.size() / 3) > HungMostTriangles;
		const Shape& One = Out.bLighter ? Real.Far : Real.Near;
		Out.First.push_back(0);
		for (const Station& Each : Stations)
		{
			if (Each.bSeen)
			{
				const int Base = Out.Is.Count();
				const double C = std::cos(Each.NoseUp), Si = std::sin(Each.NoseUp);
				const auto Turned = [C, Si](const V3& A) { return V3{ A.X * C - A.Z * Si, A.Y, A.X * Si + A.Z * C }; };
				for (int K = 0; K < One.Count(); ++K) Making::Add(Out.Is, Each.At + Turned(Making::PointOf(One, K)), Turned(Making::FacingOf(One, K)), One.Paints[static_cast<size_t>(K)]);
				for (const int T : One.Triangles) Out.Is.Triangles.push_back(Base + T);
			}
			Out.First.push_back(Out.Is.Count());
		}
		return Out;
	}

	/** How many of the load's first points have gone with the Away bombs let go. */
	inline int PointsGone(const HungLoad& Load, int Away)
	{
		return Load.First.empty() ? 0 : Load.First[static_cast<size_t>(std::clamp(Away, 0, static_cast<int>(Load.First.size()) - 1))];
	}
}
