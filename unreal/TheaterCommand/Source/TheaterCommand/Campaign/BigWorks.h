#pragma once

#include <cmath>
#include <vector>

/**
 * ---- (release 2, tc.Map.BigWorks; Brian, 24 December 2026: "Make factories more noticeable on the map because they are
 * strategic assets to attack or try to capture"; his pick the same day, "Factory signs and smoking factories")
 *
 * THE GREAT WORKS. A town's factories stood as sheds the size of its houses, among its houses. With this on they stand
 * beside the town in one row, a tall brick hall with a saw-tooth roof and one great stack for each factory, so that the
 * stacks are counted at a glance and their smoke is seen from high up. A works the player knows to be bombed out stands
 * roofless with a broken stack, and a town with nothing on order keeps only a thin pale smoke.
 *
 * This file is where the row stands and how large it is, in the map's own units (x east, y south), in plain C++ with no
 * engine, so that it can be built and checked alone (Tools/big_works/run.sh). The map's actor says what the ground is and
 * what already stands there; what comes out is the middle of the yard, how many rows and at what size. The row always runs
 * from west to east with its gates toward the player, who looks north, whichever side of the town it stands on.
 */
namespace TheaterBigWorks
{
	/** The most halls a town shows; past it the number on the town's sign says the rest. */
	constexpr int Most = 6;
	/** A town's builder's unit in the map's units (UnitScale x 2.1 on the table): the houses are built to it, and so are the works. */
	constexpr double Unit = 2.1;

	// One hall and its stack, in that unit, at size 1.
	constexpr double HallDeep = 2.3, HallWide = 1.06, HallHigh = 0.72;
	constexpr double StackNorth = 1.35, StackTall = 4.8, StackFoot = 0.24, StackTop = 0.15;
	constexpr double YardDeep = 3.1, YardSpare = 0.5;

	constexpr double Pitch(int Halls) { return Halls <= 3 ? 1.42 : 1.26; } // from hall to hall
	constexpr int Shown(int Factories) { return Factories < 0 ? 0 : Factories > Most ? Most : Factories; }
	/** How many halls a town's yard is laid out for: beside one or two there is room for one more, so that the first factory its owner adds stands beside the others and the yard does not move. */
	constexpr int Planned(int Factories) { return Factories <= 0 ? 0 : Factories <= 2 ? Factories + 1 : Shown(Factories); }
	constexpr int Columns(int Halls, int Rows) { return (Halls + Rows - 1) / Rows; }

	/** A way to lay the halls: in one row or two, and at what size. The first is tried first. */
	struct FLay
	{
		int Rows;
		double Size;
	};
	constexpr int Lays = 6;
	constexpr FLay LayAt(int Index)
	{
		return Index == 0 ? FLay{ 1, 1.12 } : Index == 1 ? FLay{ 1, 0.94 } : Index == 2 ? FLay{ 2, 0.94 } : Index == 3 ? FLay{ 1, 0.76 } : Index == 4 ? FLay{ 2, 0.76 } : FLay{ 2, 0.6 };
	}
	/** Half the yard's breadth from west to east and half its depth, in the map's units. */
	constexpr double HalfWide(int Halls, const FLay& Lay) { return 0.5 * (Columns(Halls, Lay.Rows) * Pitch(Halls) + YardSpare) * Unit * Lay.Size; }
	constexpr double HalfDeep(const FLay& Lay) { return 0.5 * Lay.Rows * YardDeep * Unit * Lay.Size; }

	/** Where a hall stands from the middle of the yard, in the builder's unit times the size: north and east. (The south row fills first.) */
	struct FHall
	{
		double North, East;
	};
	inline FHall HallAt(int Index, int Halls, const FLay& Lay)
	{
		const int Wide = Columns(Halls, Lay.Rows), Row = Index / Wide, InRow = Row + 1 < Lay.Rows ? Wide : Halls - Wide * (Lay.Rows - 1);
		return FHall{ (Row - 0.5 * (Lay.Rows - 1)) * YardDeep, (Index - Row * Wide - 0.5 * (InRow - 1)) * Pitch(Halls) };
	}

	/** In how many rows the halls that stand now are laid in a yard planned for more: two are never stood behind one another. */
	constexpr int RowsNow(int Halls, int PlannedFor, const FLay& Lay) { return Halls <= Columns(PlannedFor < Halls ? Halls : PlannedFor, Lay.Rows) ? 1 : Lay.Rows; }

	/** A round place the yard keeps off (an army's base, an airfield), and what it costs to stand wholly on it. */
	struct FPlace
	{
		double X, Y, Radius, Cost;
	};
	/**
	 * The ground north of an army's base, which its flag, the plate under it and the pole hang before from where the game is
	 * played (Hamburg's two halls stood there in the Mac's pictures of 24 December): some five to nineteen units behind it, a
	 * little to the east, where the cloth flies. A yard would rather stand elsewhere, but not at any price: armies march off.
	 */
	inline FPlace BehindFlag(double X, double Y) { return FPlace{ X + 2.5, Y - 12.0, 7.0, 28.0 }; }
	/** A line it keeps off (a river, a railway): from, to, how far to either side, and what it costs to lie across it. */
	struct FLine
	{
		double FromX, FromY, ToX, ToY, Off, Cost;
	};
	enum class EGround
	{
		Sea,
		Own,
		Other
	};
	struct FSpot
	{
		double X = 0.0, Y = 0.0;
		FLay Lay{ 1, 1.0 };
		double Cost = 1.0e9; // under Clear: nothing stands there; at or past Hopeless: no ground for it at all
	};
	constexpr double Clear = 30.0, Hopeless = 1000.0;

	inline double LineOff(double PX, double PY, const FLine& Line)
	{
		const double DX = Line.ToX - Line.FromX, DY = Line.ToY - Line.FromY, Long = DX * DX + DY * DY;
		const double T = Long > 0.0 ? std::fmin(std::fmax(((PX - Line.FromX) * DX + (PY - Line.FromY) * DY) / Long, 0.0), 1.0) : 0.0;
		return std::hypot(PX - Line.FromX - T * DX, PY - Line.FromY - T * DY);
	}

	/** How far a point X, Y from the yard's middle lies outside the yard (0 inside it). */
	inline double OffYard(double X, double Y, double Wide, double Deep) { return std::hypot(std::fmax(std::fabs(X) - Wide, 0.0), std::fmax(std::fabs(Y) - Deep, 0.0)); }

	/**
	 * Whether a word lettered on the ground is lost at a yard: X, Y from the yard's middle to the word's, half its length and
	 * how tall it is. The halls hide a little of the ground behind them from a player who looks north, and their stacks more
	 * of it (Behind says how much counts; 9 is all that a stack covers but its smoke).
	 */
	inline bool HidesWord(double X, double Y, double Wide, double Deep, double HalfLong, double Tall, double Behind)
	{
		return std::fabs(X) < Wide + HalfLong + 0.4 && Y < Deep + 0.5 * Tall + 0.4 && Y > -(Deep + 0.5 * Tall + Behind);
	}

	/** What a yard would cost at a place: its ground first, at its corners, its sides and its middle; then what stands there. Stops once it is past Enough. */
	template <class GroundAt>
	double CostOf(double X, double Y, double Wide, double Deep, const std::vector<FPlace>& Places, const std::vector<FLine>& Rails, double Enough, GroundAt&& Ground)
	{
		double Cost = 0.0;
		for (const FPlace& Place : Places)
		{
			const double Off = OffYard(Place.X - X, Place.Y - Y, Wide, Deep);
			if (Off < Place.Radius)
			{
				Cost += Place.Cost * (0.35 + 0.65 * (1.0 - Off / Place.Radius));
			}
		}
		if (Cost >= Enough)
		{
			return Cost;
		}
		static const double Alongs[5] = { -1.0, -0.5, 0.0, 0.5, 1.0 }, Downs[3] = { -1.0, 0.0, 1.0 };
		for (const double Down : Downs)
		{
			for (const double Along : Alongs)
			{
				const double PX = X + Along * Wide, PY = Y + Down * Deep;
				const EGround Here = Ground(PX, PY);
				Cost += Here == EGround::Sea ? Hopeless : Here == EGround::Other ? 26.0 : 0.0;
				if (Cost >= Enough)
				{
					return Cost;
				}
			}
		}
		for (const FLine& Line : Rails)
		{
			// (across the yard anywhere: at any of the same points, or between two of them)
			double Near = 1.0e9;
			for (const double Down : Downs)
			{
				for (const double Along : Alongs)
				{
					Near = std::fmin(Near, LineOff(X + Along * Wide, Y + Down * Deep, Line));
				}
			}
			const double Between = std::fmax(0.25 * Wide, 0.5 * Deep);
			Cost += Near < Line.Off ? Line.Cost : Near < Line.Off + 0.6 * Between ? 0.5 * Line.Cost : 0.0;
			if (Cost >= Enough)
			{
				return Cost;
			}
		}
		return Cost;
	}

	/** The bearings tried, in degrees east of north, the ones liked best first: west of the town, where its works always stood, then east; not before it, where its name hangs. */
	constexpr int Bearings = 16;
	inline double BearingAt(int Index)
	{
		static const double Each[Bearings] = { 270.0, 285.0, 255.0, 90.0, 75.0, 105.0, 300.0, 240.0, 315.0, 60.0, 120.0, 330.0, 45.0, 0.0, 225.0, 135.0 };
		return Each[Index];
	}

	/**
	 * How far from the town's middle the yard's nearest side stands: against its last roofs; or, for a town with roofs to
	 * spare, some way in among them (its builder leaves the yard clear), which is how the great cities of
	 * small provinces, Paris and London, have their works at full size; or a little way out in the fields.
	 */
	constexpr int Steps = 5;
	inline double StandOff(int Step, double Roofs)
	{
		return Step == 0 ? Roofs + 0.4 : Step == 1 ? (Roofs >= 7.0 ? 0.75 * Roofs : -1.0) : Step == 2 ? (Roofs >= 14.0 ? 0.6 * Roofs : -1.0) : Roofs + 0.4 + 2.2 * (Step - 2);
	}
	constexpr double StepCost(int Step) { return Step == 0 ? 0.0 : Step == 1 ? 6.0 : Step == 2 ? 10.0 : 3.0 * (Step - 2); }

	/**
	 * Where a town's works stand: against its last roofs (Roofs is how far they reach from X, Y), at the largest size and in
	 * the fewest rows that find clear ground there; where nothing is clear, the least bad of all.
	 */
	template <class GroundAt>
	FSpot Choose(double X, double Y, double Roofs, int Halls, const std::vector<FPlace>& Places, const std::vector<FLine>& Lines, GroundAt&& Ground)
	{
		FSpot Best;
		const int Count = Halls < 1 ? 1 : Shown(Halls);
		for (int Which = 0; Which < Lays; ++Which)
		{
			const FLay Lay = LayAt(Which);
			if (Lay.Rows > 1 && Count < 3)
			{
				continue; // (two halls are never stood behind one another)
			}
			const double Wide = HalfWide(Count, Lay), Deep = HalfDeep(Lay);
			for (int Turn = 0; Turn < Bearings; ++Turn)
			{
				const double Rad = BearingAt(Turn) * 3.14159265358979323846 / 180.0, East = std::sin(Rad), South = -std::cos(Rad);
				for (int Step = 0; Step < Steps; ++Step)
				{
					const double Off = StandOff(Step, Roofs), Fond = Which * 9.0 + Turn * 0.9 + StepCost(Step);
					if (Off < 0.0 || Fond >= Best.Cost)
					{
						continue;
					}
					// (how far out the yard's middle is when its nearest side or corner is that far from the town's middle)
					double Far = Off;
					while (OffYard(East * Far, South * Far, Wide, Deep) < Off && Far < Off + 40.0)
					{
						Far += 0.25;
					}
					const double PX = X + East * Far, PY = Y + South * Far;
					const double Cost = Fond + CostOf(PX, PY, Wide, Deep, Places, Lines, Best.Cost - Fond, Ground);
					if (Cost < Best.Cost)
					{
						Best.X = PX;
						Best.Y = PY;
						Best.Lay = Lay;
						Best.Cost = Cost;
					}
				}
			}
			if (Best.Cost < Clear)
			{
				break;
			}
		}
		return Best;
	}

	// ---- The smoke. Every stack of a town at work sends up a heavy brown smoke that leans with the wind; one with
	// nothing on order keeps a thin pale one, so that a cold works is told from a busy one; a wreck sends up none.

	/** How many plumes are drawn at once at most: those nearest what the eye looks at. */
	constexpr int MostPlumes = 48;
	/** From how far off a town's stacks smoke as one plume, larger for more of them, and a town of a single one not at all (the eye's distance in the table's units). */
	constexpr double OnePlumeFrom = 6200.0;
	constexpr int FewestFromFar = 2;
	/** How large that one plume is beside a single stack's. */
	inline double Together(int Stacks) { return 1.0 + 0.22 * ((Stacks < 1 ? 1 : Stacks) - 1); }
	/** How much larger than life that plume is drawn as the eye rises, so that a town of factories is still told by its smoke from where a whole country is in sight. */
	inline double Farther(double EyeDistance) { return std::fmin(std::fmax(EyeDistance / OnePlumeFrom, 1.0), 2.1); }
	/** The puffs of one plume, and how long one of them lives, in seconds. */
	constexpr int BusyPuffs = 13, IdlePuffs = 4;
	constexpr double PuffLife = 9.0;

	/** One puff of a plume at its age, 0 as it leaves the stack to 1 as it is gone: how far up and downwind of the stack's top and how large, in the yard's own unit, how thick, and how far its brown has paled. */
	struct FPuff
	{
		double Up, Lee, Out, Thick, Paled;
	};
	inline FPuff PuffAt(double Age, bool bIdle)
	{
		const double Born = Age < 0.07 ? Age / 0.07 : 1.0, Left = 1.0 - Age;
		return bIdle ? FPuff{ 3.0 * Age, 0.3 * Age + 1.5 * Age * Age, 0.13 + 0.5 * Age, 0.2 * Born * Left, 1.0 }
			: FPuff{ 7.0 * Age, 0.8 * Age + 5.6 * Age * Age, 0.4 + 2.7 * Age, 0.92 * Born * std::pow(Left, 1.1), std::pow(Age, 0.7) };
	}

	// ---- (The Mac's pictures of 24 December: the smoke of London and of Cologne lay over the army beside them.) A plume
	// thins out where it would pass before an army, and stays thin from there on, as smoke does that the wind has torn; the
	// army is seen through it. All in the table's units, z up.

	/** A round body on the table: a puff of smoke, or an army's models on their base; or the eye, which has no breadth. */
	struct FBody
	{
		double X, Y, Z, Radius;
	};
	inline double Eased(double T)
	{
		const double C = std::fmin(std::fmax(T, 0.0), 1.0);
		return C * C * (3.0 - 2.0 * C);
	}
	/** How far a puff lies over an army as the eye sees them: 1 where it is before it, 0 beside it or behind it. */
	inline double Covers(const FBody& Eye, const FBody& Puff, const FBody& Army)
	{
		const double DX = Puff.X - Eye.X, DY = Puff.Y - Eye.Y, DZ = Puff.Z - Eye.Z, Far = std::sqrt(DX * DX + DY * DY + DZ * DZ);
		if (Far < 1.0 || Army.Radius <= 0.0)
		{
			return 0.0;
		}
		const double AX = Army.X - Eye.X, AY = Army.Y - Eye.Y, AZ = Army.Z - Eye.Z, Along = (AX * DX + AY * DY + AZ * DZ) / Far;
		if (Along <= Far)
		{
			return 0.0; // (the army stands before the smoke)
		}
		const double Off = std::sqrt(std::fmax(AX * AX + AY * AY + AZ * AZ - Along * Along, 0.0)), Broad = Puff.Radius * Along / Far;
		return Eased((Along - Far) / (0.5 * Army.Radius)) * (1.0 - Eased((Off - Army.Radius - 0.6 * Broad) / (0.4 * Army.Radius + 0.4 * Broad)));
	}
	/** How much of a plume's thickness is left along its way, at so many ages from the stack's mouth to its end. */
	constexpr int VeilSteps = 9;
	struct FVeil
	{
		double Left[VeilSteps];
		double At(double Age) const
		{
			const double Step = std::fmin(std::fmax(Age, 0.0), 1.0) * (VeilSteps - 1);
			const int Low = Step >= VeilSteps - 1 ? VeilSteps - 2 : static_cast<int>(Step);
			return Left[Low] + (Left[Low + 1] - Left[Low]) * (Step - Low);
		}
	};
	/** The least of it that is left before an army, by the eye's distance: from high up a town of factories is told by its smoke, and there it is left alone. */
	inline double VeilLeast(double EyeDistance) { return 0.22 + 0.78 * Eased((EyeDistance - 7000.0) / 4000.0); }
	/** The plume of the stack whose mouth is at Top, Large as it is drawn and blown toward LeeX, LeeY (of length 1), before these armies. */
	inline FVeil VeilOf(const FBody& Eye, const FBody& Top, double LeeX, double LeeY, double Large, bool bIdle, double Least, const std::vector<FBody>& Armies)
	{
		FVeil Veil;
		double Covered[VeilSteps] = {};
		for (const FBody& Army : Armies)
		{
			// (none that the plume cannot reach on the screen: it is some seven of its measures long and as high, and seen from forty degrees up at the lowest)
			if (std::hypot(Army.X - Top.X, Army.Y - Top.Y) > 20.0 * Large + 2.0 * Army.Radius)
			{
				continue;
			}
			for (int Step = 0; Step < VeilSteps; ++Step)
			{
				const FPuff Of = PuffAt(static_cast<double>(Step) / (VeilSteps - 1), bIdle);
				const FBody Puff{ Top.X + LeeX * Of.Lee * Large, Top.Y + LeeY * Of.Lee * Large, Top.Z + Of.Up * Large, Of.Out * Large };
				Covered[Step] = std::fmax(Covered[Step], Covers(Eye, Puff, Army));
			}
		}
		for (int Step = 0; Step < VeilSteps; ++Step)
		{
			Covered[Step] = std::fmax(Covered[Step], Step > 0 ? Covered[Step - 1] : 0.0);
			Veil.Left[Step] = 1.0 - (1.0 - Least) * Covered[Step];
		}
		return Veil;
	}
}
// ---- (end release 2)
