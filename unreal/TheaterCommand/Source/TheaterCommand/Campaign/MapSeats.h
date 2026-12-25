#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "Campaign/BigWorks.h"

/**
 * ---- (release 2, tc.Map.TrueSeats; the faults M1, M2 and M3 of the MacBook Air's pictures of 25 December 2026)
 *
 * WHERE A PROVINCE'S SHIPYARD AND AIRFIELD STAND. Both were put at a wished bearing from the town, tried by one point
 * each: a shipyard with no shore on that bearing was built in a field, on the runways south of London; Kent's airfield had
 * its middle on land and a third of itself over the sea; and the one north of Rome, laid at the height of its middle, was
 * half inside a hill. Now the shipyard is seated first, on the province's own shore and square to it, with land behind it
 * and open water before it; then the airfield, by its whole outline: on dry level ground, off the shipyard, the
 * factories, the armies, the rivers and the railways. Its ground is levelled at the height of the highest point it covers,
 * and banks run down from it to the land round it, so that no hill comes through a runway and no edge hangs in the air.
 *
 * In the map's own units (x east, y south), in plain C++ with no engine, so that it is built and checked alone
 * (Tools/true_seats/run.sh). The map's actor says what the ground is and what already stands there.
 */
namespace TheaterMapSeats
{
	using TheaterBigWorks::FLine;
	using TheaterBigWorks::FPlace;

	// What the map's actor is asked about a place: Ground, how high it lies and how thick the woods are on it (0 to 1), and
	// Own, whether it is the province's own, which costs more to find and is asked where it matters only.
	struct FGround
	{
		double High = 0.0, Wood = 0.0;
		/** (water is drawn to a hair above the sea's own height) */
		bool Dry() const { return High > 0.03; }
	};
	/** An oblong the works keep off (the factories' yard): its middle, half its breadth from west to east and half its depth, and what it costs to stand on it. */
	struct FBlock
	{
		double X, Y, Wide, Deep, Cost;
	};

	constexpr double Pi = 3.14159265358979323846;
	constexpr double Unit = TheaterBigWorks::Unit;
	/** An airfield's own unit, in the map's units: ShowBuildings lays its parts by it. */
	constexpr double FieldUnit = Unit * 1.3;
	/** How long and how wide an airfield's grass is, by its size (1 to 4), in that unit. */
	constexpr double FieldLong(int Size) { return 2.9 + 0.45 * Size; }
	constexpr double FieldWide(int Size) { return 1.5 + 0.3 * Size; }
	/** Half its reach either way with its ragged edge, in the map's units. */
	constexpr double FieldHalfLong(int Size) { return FieldLong(Size) * 0.53 * 1.07 * FieldUnit; }
	constexpr double FieldHalfWide(int Size) { return FieldWide(Size) * 0.55 * 1.07 * FieldUnit; }
	/** A shipyard: from its middle back to the wall of its shed, forward to the foot of its slips, and to either side with three of them. */
	constexpr double YardBack = 2.05 * Unit, YardAhead = 1.2 * Unit, YardHalfWide = 1.1 * Unit;

	/** A thing's own way on the map: Turn is the way its length points on the table, in degrees (0 north, 90 east), as the models are turned. */
	struct FWay
	{
		double AlongX, AlongY, AcrossX, AcrossY;
		explicit FWay(double Turn)
			: AlongX(std::sin(Turn * Pi / 180.0)), AlongY(-std::cos(Turn * Pi / 180.0)), AcrossX(std::cos(Turn * Pi / 180.0)), AcrossY(std::sin(Turn * Pi / 180.0))
		{
		}
	};

	/** Whether a line passes within Off of an oblong whose middle is X, Y. */
	inline bool Crosses(double X, double Y, const FWay& Way, double Long, double Wide, const FLine& Line)
	{
		const double AX = Line.FromX - X, AY = Line.FromY - Y, BX = Line.ToX - X, BY = Line.ToY - Y;
		const double From[2] = { AX * Way.AlongX + AY * Way.AlongY, AX * Way.AcrossX + AY * Way.AcrossY }, To[2] = { BX * Way.AlongX + BY * Way.AlongY, BX * Way.AcrossX + BY * Way.AcrossY };
		const double Reach[2] = { Long + Line.Off, Wide + Line.Off };
		double Enters = 0.0, Leaves = 1.0;
		for (int Side = 0; Side < 2; ++Side)
		{
			const double Step = To[Side] - From[Side];
			if (std::fabs(Step) < 1.0e-9)
			{
				if (std::fabs(From[Side]) > Reach[Side])
				{
					return false;
				}
				continue;
			}
			const double One = (-Reach[Side] - From[Side]) / Step, Two = (Reach[Side] - From[Side]) / Step;
			Enters = std::fmax(Enters, std::fmin(One, Two));
			Leaves = std::fmin(Leaves, std::fmax(One, Two));
		}
		return Enters <= Leaves;
	}

	/** What stands where an oblong would lie, reckoned as TheaterBigWorks::CostOf reckons it: round places, oblongs and lines. */
	inline double Taken(double X, double Y, const FWay& Way, double Long, double Wide, const std::vector<FPlace>& Places, const std::vector<FBlock>& Blocks, const std::vector<FLine>& Lines, double Enough)
	{
		double Cost = 0.0;
		for (const FPlace& Place : Places)
		{
			const double DX = Place.X - X, DY = Place.Y - Y;
			const double Off = TheaterBigWorks::OffYard(DX * Way.AlongX + DY * Way.AlongY, DX * Way.AcrossX + DY * Way.AcrossY, Long, Wide);
			if (Off < Place.Radius)
			{
				Cost += Place.Cost * (0.35 + 0.65 * (1.0 - Off / Place.Radius));
			}
		}
		for (const FBlock& Block : Blocks)
		{
			// (two oblongs lie apart if they do along one of their four sides' ways)
			const double DX = Block.X - X, DY = Block.Y - Y;
			const double Apart = std::fmax(std::fmax(std::fabs(DX) - Block.Wide - std::fabs(Way.AlongX) * Long - std::fabs(Way.AcrossX) * Wide, std::fabs(DY) - Block.Deep - std::fabs(Way.AlongY) * Long - std::fabs(Way.AcrossY) * Wide),
				std::fmax(std::fabs(DX * Way.AlongX + DY * Way.AlongY) - Long - std::fabs(Way.AlongX) * Block.Wide - std::fabs(Way.AlongY) * Block.Deep, std::fabs(DX * Way.AcrossX + DY * Way.AcrossY) - Wide - std::fabs(Way.AcrossX) * Block.Wide - std::fabs(Way.AcrossY) * Block.Deep));
			if (Apart < 0.6)
			{
				Cost += Block.Cost * (0.4 + 0.6 * std::fmin((0.6 - Apart) / 3.0, 1.0));
			}
		}
		if (Cost >= Enough)
		{
			return Cost;
		}
		for (const FLine& Line : Lines)
		{
			Cost += Crosses(X, Y, Way, Long, Wide, Line) ? Line.Cost : 0.0;
		}
		return Cost;
	}

	// ---- The shipyard.

	struct FYard
	{
		double X = 0.0, Y = 0.0, Turn = 0.0; // its middle, and the way its slips run down to the water (degrees on the table)
		double Base = 0.0, Foot = 0.0;		 // how high its ground is levelled, and the lowest the land under it lies
		double Cost = 1.0e9;
		bool bStands = false;
	};

	/** What a yard costs at a place by the ground under it: land behind the water's edge, water before it, level. Says how high its ground must be. */
	template <class GroundAt, class OwnAt>
	double YardGround(double X, double Y, const FWay& Way, double Enough, double& OutBase, double& OutFoot, GroundAt&& Ground, OwnAt&& Own)
	{
		double Cost = 0.0, Highest = 0.0, Lowest = 1.0e9;
		for (const double Along : { -1.0, -0.62, -0.25, 1.05, 1.7 })
		{
			for (const double Across : { -1.0, 0.0, 1.0 })
			{
				const double Out = Along < 0.0 ? Along * YardBack : Along * YardAhead;
				const double PX = X + Way.AlongX * Out + Way.AcrossX * Across * YardHalfWide, PY = Y + Way.AlongY * Out + Way.AcrossY * Across * YardHalfWide;
				const FGround Here = Ground(PX, PY);
				if (Along < 0.0)
				{
					Cost += !Here.Dry() ? 26.0 : Across == 0.0 && !Own(PX, PY) ? 3.0 : 0.0;
					Highest = std::fmax(Highest, Here.High);
					Lowest = std::fmin(Lowest, Here.High);
				}
				else
				{
					Cost += Here.Dry() ? (Along < 1.5 ? 26.0 : 9.0) : 0.0;
				}
				if (Cost >= Enough)
				{
					return Cost;
				}
			}
		}
		OutBase = Highest;
		OutFoot = std::fmax(std::fmin(Lowest, Highest), 0.0);
		return Cost + 9.0 * std::fmax(Highest - OutFoot - 0.35, 0.0);
	}

	/**
	 * Where a town's shipyard stands: at the water's edge, of its own province if it has one, as near the town as may be but
	 * outside its roofs, its slips square to the shore. Not found, bStands is false: there is no shore in reach.
	 */
	template <class GroundAt, class OwnAt>
	FYard SeatYard(double X, double Y, double Roofs, const std::vector<FPlace>& Places, const std::vector<FBlock>& Blocks, const std::vector<FLine>& Lines, GroundAt&& Ground, OwnAt&& Own)
	{
		constexpr int Bearings = 48;
		constexpr double Stride = 0.8, Farthest = 44.0;
		FYard Best;
		// One place at the water's edge, and what it costs before its ground is looked at.
		auto Try = [&](double ShoreX, double ShoreY, double Fond)
		{
			// (the way the water lies: every way round the place that is wet, less every way that is dry)
			double WetX = 0.0, WetY = 0.0;
			for (int Round = 0; Round < 24; ++Round)
			{
				const double Rad = Round * Pi / 12.0, OX = std::cos(Rad), OY = std::sin(Rad);
				for (const double Reach : { 1.8, 3.8 })
				{
					const double Sign = Ground(ShoreX + OX * Reach, ShoreY + OY * Reach).Dry() ? -1.0 : 1.0;
					WetX += Sign * OX;
					WetY += Sign * OY;
				}
			}
			const double Much = std::hypot(WetX, WetY);
			if (Much < 3.0)
			{
				return; // (a spit or a channel: no side that is the sea's)
			}
			const double SeaX = WetX / Much, SeaY = WetY / Much, Turn = std::atan2(SeaX, -SeaY) * 180.0 / Pi;
			const FWay Way(Turn);
			const double PX = ShoreX - SeaX * 1.1, PY = ShoreY - SeaY * 1.1;
			double Cost = Fond;
			// (its shed and its slips off the town's own roofs)
			for (const double Along : { -YardBack, -0.5 * YardBack, 0.0 })
			{
				for (const double Across : { -YardHalfWide, YardHalfWide })
				{
					Cost += 4.0 * std::fmax(Roofs - std::hypot(PX + Way.AlongX * Along + Way.AcrossX * Across - X, PY + Way.AlongY * Along + Way.AcrossY * Across - Y), 0.0);
				}
			}
			const double Middle = 0.5 * (YardAhead - YardBack), HalfLong = 0.5 * (YardAhead + YardBack);
			Cost += Cost < Best.Cost ? Taken(PX + Way.AlongX * Middle, PY + Way.AlongY * Middle, Way, HalfLong, YardHalfWide, Places, Blocks, Lines, Best.Cost - Cost) : 0.0;
			if (Cost >= Best.Cost)
			{
				return;
			}
			double Base = 0.0, Foot = 0.0;
			Cost += YardGround(PX, PY, Way, Best.Cost - Cost, Base, Foot, Ground, Own);
			if (Cost < Best.Cost)
			{
				Best = FYard{ PX, PY, Turn, Base, Foot, Cost, true };
			}
		};
		// Outward from the last roofs, a ring at a time all round the town, until the shores farther out cost more than the
		// best that is found; then, where none is good, the shores among the town's own roofs.
		for (const bool bAmongRoofs : { false, true })
		{
			const double First = bAmongRoofs ? 1.6 : Roofs, Last = bAmongRoofs ? Roofs : Roofs + Farthest;
			bool bWasDry[Bearings];
			for (int Step = 0; First + Step * Stride <= Last; ++Step)
			{
				const double Out = First + Step * Stride;
				const double Fond = bAmongRoofs ? 14.0 : 0.55 * std::fmax(Out - Stride - Roofs - YardHalfWide, 0.0);
				if (Fond >= Best.Cost)
				{
					break;
				}
				for (int Turned = 0; Turned < Bearings; ++Turned)
				{
					const double Rad = Turned * 2.0 * Pi / Bearings, East = std::sin(Rad), South = -std::cos(Rad);
					const bool bDry = Ground(X + East * Out, Y + South * Out).Dry();
					const bool bEdge = Step > 0 && !bDry && bWasDry[Turned];
					bWasDry[Turned] = bDry;
					// (open water, not a pond)
					if (!bEdge || Ground(X + East * (Out + 2.6), Y + South * (Out + 2.6)).Dry())
					{
						continue;
					}
					// (the water's edge between the two steps, to a tenth of a unit)
					double Dry = Out - Stride, Wet = Out;
					for (int Half = 0; Half < 3; ++Half)
					{
						const double Between = 0.5 * (Dry + Wet);
						(Ground(X + East * Between, Y + South * Between).Dry() ? Dry : Wet) = Between;
					}
					// (a neighbour's shore for want of its own: London's docks lie down its river, in the next province)
					const double Near = bAmongRoofs ? 14.0 + 3.0 * (Roofs - Dry) : 0.55 * std::fmax(Dry - Roofs - YardHalfWide, 0.0);
					Try(X + East * Dry, Y + South * Dry, Near + (Own(X + East * (Dry - 0.4), Y + South * (Dry - 0.4)) ? 0.0 : 24.0));
				}
			}
		}
		return Best;
	}

	// ---- The airfield.

	struct FAirfieldSeat
	{
		double X = 0.0, Y = 0.0, Turn = 0.0; // its middle, and the way its first runway lies (degrees on the table)
		double Share = 1.0;					 // how large it is laid: less than whole on an island too small for it
		double Cost = 1.0e9;
		int Wet = 0;	   // how many of the places it was tried at are in water
		bool bStands = false;
	};
	/** The least an airfield is laid. */
	constexpr double LeastShare = 0.4;

	/** How the ground lies under a field: how high its highest point and its lowest are, how much is wet, foreign or wooded. */
	struct FLie
	{
		double Highest = 0.0, Lowest = 1.0e9, Wood = 0.0;
		int Wet = 0, Foreign = 0, Tried = 0;
	};
	/** Looks at the ground all over an airfield's oblong, its bank with it, at places some unit and a half apart; past MostWet wet ones it stops. */
	template <class GroundAt, class OwnAt>
	FLie LieOf(double X, double Y, const FWay& Way, double HalfLong, double HalfWide, int MostWet, GroundAt&& Ground, OwnAt&& Own)
	{
		FLie Lie;
		const int Longs = std::max(static_cast<int>(std::ceil(2.0 * HalfLong / 1.6)), 3), Wides = std::max(static_cast<int>(std::ceil(2.0 * HalfWide / 1.6)), 2);
		// (its edge first: that is where it meets the sea)
		for (const bool bEdge : { true, false })
		{
			for (int I = 0; I <= Longs; ++I)
			{
				for (int J = 0; J <= Wides; ++J)
				{
					const bool bCorner = (I == 0 || I == Longs) && (J == 0 || J == Wides);
					if (bEdge != (I == 0 || I == Longs || J == 0 || J == Wides))
					{
						continue;
					}
					// (its corners are rounded)
					const double Along = (2.0 * I / Longs - 1.0) * HalfLong * (bCorner ? 0.88 : 1.0), Across = (2.0 * J / Wides - 1.0) * HalfWide * (bCorner ? 0.88 : 1.0);
					const double PX = X + Way.AlongX * Along + Way.AcrossX * Across, PY = Y + Way.AlongY * Along + Way.AcrossY * Across;
					const FGround Here = Ground(PX, PY);
					++Lie.Tried;
					Lie.Wet += Here.Dry() ? 0 : 1;
					Lie.Foreign += bEdge && (I + J) % 2 == 0 && Here.Dry() && !Own(PX, PY) ? 1 : 0;
					Lie.Wood += Here.Wood;
					Lie.Highest = std::fmax(Lie.Highest, Here.High);
					Lie.Lowest = std::fmin(Lie.Lowest, std::fmax(Here.High, 0.0));
					if (Lie.Wet > MostWet)
					{
						return Lie;
					}
				}
			}
		}
		Lie.Wood /= std::max(Lie.Tried, 1);
		return Lie;
	}

	/** What it costs to lay an airfield on ground that rises so much under it. */
	inline double Rough(double Rises) { return 11.0 * std::fmax(Rises - 0.3, 0.0); }

	/** How far an airfield keeps from the water and from what stands round it, for its bank. */
	constexpr double FieldBank = 0.55;

	/**
	 * Where a town's airfield stands: to the south-west of it, where it always was wished, with its long side to the town;
	 * else round the town, nearer or farther, turned, and at last smaller, by what costs least. Not found, bStands is false:
	 * an islet that half of the smallest field would not stand on, which shows none, as before.
	 */
	template <class GroundAt, class OwnAt>
	FAirfieldSeat SeatField(double X, double Y, double Roofs, int Size, const std::vector<FPlace>& Places, const std::vector<FBlock>& Blocks, const std::vector<FLine>& Lines, GroundAt&& Ground, OwnAt&& Own)
	{
		struct FTry
		{
			double Bearing, Off, Slant, Fond;
		};
		static const std::vector<FTry> Tries = []
		{
			std::vector<FTry> All;
			struct FEach
			{
				double Is, Costs;
			};
			// (bearings in degrees east of north: the wished one is the map's 10 west and 13 south)
			for (const FEach& Round : { FEach{ 0.0, 0.0 }, FEach{ 22.0, 1.0 }, FEach{ -22.0, 1.0 }, FEach{ 45.0, 2.0 }, FEach{ -45.0, 2.2 }, FEach{ 70.0, 3.4 }, FEach{ -70.0, 3.6 }, FEach{ 95.0, 4.8 }, FEach{ -95.0, 5.0 }, FEach{ 125.0, 6.4 }, FEach{ -125.0, 6.6 }, FEach{ 155.0, 7.6 }, FEach{ -155.0, 7.8 }, FEach{ 180.0, 8.0 } })
			{
				for (const FEach& Off : { FEach{ 4.6, 0.0 }, FEach{ 2.0, 0.8 }, FEach{ 8.0, 1.6 }, FEach{ 12.0, 4.0 }, FEach{ 17.0, 7.0 }, FEach{ 23.0, 11.0 }, FEach{ 30.0, 16.0 }, FEach{ -2.5, 45.0 }, FEach{ -5.0, 80.0 } })
				{
					for (const FEach& Slant : { FEach{ 0.0, 0.0 }, FEach{ 35.0, 0.9 }, FEach{ -35.0, 1.0 }, FEach{ 90.0, 1.7 } })
					{
						All.push_back(FTry{ 217.57 + Round.Is, Off.Is, Slant.Is, Round.Costs + Off.Costs + Slant.Costs });
					}
				}
			}
			std::stable_sort(All.begin(), All.end(), [](const FTry& A, const FTry& B) { return A.Fond < B.Fond; });
			return All;
		}();
		FAirfieldSeat Best;
		for (const double Share : { 1.0, 0.75, 0.55, LeastShare })
		{
			const double HalfLong = FieldHalfLong(Size) * Share + FieldBank, HalfWide = FieldHalfWide(Size) * Share + FieldBank;
			const double Smaller = 130.0 * (1.0 - Share);
			for (const FTry& Try : Tries)
			{
				const double Fond = Try.Fond + Smaller;
				if (Fond >= Best.Cost)
				{
					break; // (the ones after it are liked less still)
				}
				const double Rad = Try.Bearing * Pi / 180.0, East = std::sin(Rad), South = -std::cos(Rad);
				const double Turn = Try.Bearing + 90.0 + Try.Slant;
				const FWay Way(Turn);
				// (how far out its middle is when its near side stands that far from the last roofs)
				const double Inward = std::fabs(East * Way.AlongX + South * Way.AlongY) * HalfLong + std::fabs(East * Way.AcrossX + South * Way.AcrossY) * HalfWide;
				const double Far = Roofs + Try.Off + Inward, PX = X + East * Far, PY = Y + South * Far;
				double Cost = Fond;
				if (Cost + 150.0 < Best.Cost || Own(PX, PY))
				{
					Cost += Own(PX, PY) ? 0.0 : 150.0; // (next door only for want of any dry ground of its own)
				}
				else
				{
					continue;
				}
				Cost += Taken(PX, PY, Way, HalfLong, HalfWide, Places, Blocks, Lines, Best.Cost - Cost);
				if (Cost >= Best.Cost)
				{
					continue;
				}
				// (nine places first: most of the ground that will not do is told by them)
				{
					double Highest = 0.0, Lowest = 1.0e9, Wet = 0.0;
					for (const double Along : { -0.8, 0.0, 0.8 })
					{
						for (const double Across : { -0.8, 0.0, 0.8 })
						{
							const FGround Here = Ground(PX + Way.AlongX * Along * HalfLong + Way.AcrossX * Across * HalfWide, PY + Way.AlongY * Along * HalfLong + Way.AcrossY * Across * HalfWide);
							Wet += Here.Dry() ? 0.0 : 1.0;
							Highest = std::fmax(Highest, Here.High);
							Lowest = std::fmin(Lowest, std::fmax(Here.High, 0.0));
						}
					}
					if (Cost + 60.0 * Wet + Rough(Highest - Lowest) >= Best.Cost)
					{
						continue;
					}
				}
				const FLie Lie = LieOf(PX, PY, Way, HalfLong, HalfWide, static_cast<int>(std::fmin((Best.Cost - Cost) / 60.0, 1.0e6)), Ground, Own);
				Cost += 60.0 * Lie.Wet + 5.0 * Lie.Foreign + 14.0 * Lie.Wood + Rough(Lie.Highest - Lie.Lowest);
				if (Cost < Best.Cost)
				{
					Best = FAirfieldSeat{ PX, PY, Turn, Share, Cost, Lie.Wet, Lie.Wet * 2 <= Lie.Tried };
				}
			}
		}
		return Best;
	}
}
// ---- (end release 2)
