#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

/**
 * (Release 2, tc.Map.TrueConvoys, the row trueconvoys; Brian, 26 December 2026: "I feel like we have totally skipped the submarine
 * aspect and I want that added to the game".) The campaign map's sea lanes were dotted lines on the water. Here convoys sail them:
 * merchant ships in columns, with destroyers round them, toward the port that the lane feeds. A lane that is cut is empty. On one
 * that is raided a convoy that is looked at may be struck: a torpedo's track runs in from the beam, a merchantman is hit, falls
 * astern and goes down, and the nearest escorts turn out, run down on the submarine and drop their depth charges; now and then
 * she is blown to the surface.
 *
 * This is the reckoning, plain arithmetic without Unreal, so that the cloud can check it (Tools/map_convoy/run.sh):
 *   LayWay     the way of a lane: a smooth line that keeps off the shores, cut into the stretches that have room for a convoy;
 *   PastFleets bends it round the fleets that lie on it;
 *   Form       who sails in a convoy, and where in it;
 *   Where      where a convoy is at a moment, from the clock alone;
 *   PlanStrike the whole of an attack on it, laid out as it begins: every ship's course, each charge, who goes down.
 * CampaignConvoys.cpp makes the ships, moves them and draws the rest. Decoration only: no rule reads any of it.
 *
 * Measures are map units and seconds; east is +X and south is +Y, and a heading is in radians from east toward south.
 */
namespace TheaterMapConvoy
{
	constexpr double Pi = 3.14159265358979323846;
	/** A metre of the ships', on the map: half of what the player's own fleets are drawn at, which are pieces to be taken hold of. */
	constexpr double Metre = 0.034;
	constexpr double Pace = 0.55;      // how fast a convoy sails, map units a second
	constexpr double Sprint = 2.1;     // and a destroyer that has been called out
	constexpr double Columns = 4.3;    // from one column to the next
	constexpr double Rows = 7.4;       // from one ship to the next astern (a troopship is six long)
	constexpr double RoomBroad = 10.5; // the water that three columns and their screen want on either side of their way
	constexpr double RoomNarrow = 5.4; // and two columns, with their escorts ahead and astern
	constexpr double RoomSeen = 26.0;  // how far to either side the water is looked at
	constexpr double Shortest = 74.0;  // a stretch of a lane under this is left empty
	constexpr double Apart = 118.0;    // at least so far from one convoy to the next on a stretch
	constexpr int MostOnStretch = 3;

	struct FSpot { double X = 0.0, Y = 0.0; };
	inline FSpot operator+(const FSpot& A, const FSpot& B) { return { A.X + B.X, A.Y + B.Y }; }
	inline FSpot operator-(const FSpot& A, const FSpot& B) { return { A.X - B.X, A.Y - B.Y }; }
	inline FSpot operator*(const FSpot& A, double K) { return { A.X * K, A.Y * K }; }
	inline double Size(const FSpot& A) { return std::sqrt(A.X * A.X + A.Y * A.Y); }
	inline double Smooth(double From, double To, double V) { const double T = V <= From ? 0.0 : V >= To ? 1.0 : (V - From) / (To - From); return T * T * (3.0 - 2.0 * T); }
	inline double Mix(double A, double B, double T) { return A + (B - A) * T; }
	inline double Turned(double Radians) { return Radians - 2.0 * Pi * std::floor(Radians / (2.0 * Pi) + 0.5); } // (the short way round)
	/** A throw of the dice from nought to one: the same for the same two numbers, always. */
	inline double Dice(uint32_t Own, uint32_t Which)
	{
		uint32_t H = Own * 2654435761u ^ (Which + 0x9E3779B9u) * 2246822519u;
		H ^= H >> 15; H *= 2246822519u; H ^= H >> 13; H *= 3266489917u; H ^= H >> 16;
		return static_cast<double>(H & 0xFFFFFFu) / 16777216.0;
	}

	// ---------------------------------------------------------------- the way of a lane ----

	/** A stretch of a way with room for a convoy all along it. */
	struct FStretch
	{
		double From = 0.0, To = 0.0; // along the way, for the middle of a convoy
		bool bBroad = true;          // room for three columns
	};

	/** The way that a lane's convoys sail: a place for every map unit of it. */
	struct FWay
	{
		std::vector<FSpot> Laid; // clear of the shores
		std::vector<FSpot> At;   // and as it is sailed now, round the fleets that lie on it (PastFleets)
		std::vector<double> Room; // the water on the nearer side of it, map units, no more than RoomSeen
		std::vector<FStretch> Stretches;
		double Long() const { return At.size() < 2 ? 0.0 : static_cast<double>(At.size() - 1); }
	};

	inline FSpot On(const std::vector<FSpot>& Line, double Along)
	{
		const double Last = static_cast<double>(Line.size() - 1), D = std::clamp(Along, 0.0, Last);
		const size_t K = std::min(static_cast<size_t>(D), Line.size() - 2);
		return Line[K] + (Line[K + 1] - Line[K]) * (D - static_cast<double>(K));
	}

	/** Which way a convoy of so many units heads there: between where its van is and where its rear is, so that it turns as slowly as a convoy does. */
	inline double Heads(const std::vector<FSpot>& Line, double Along, double Over = 14.0)
	{
		const FSpot D = On(Line, Along + Over) - On(Line, Along - Over);
		return std::atan2(D.Y, D.X);
	}

	/** Points a unit apart along a line of points. */
	inline std::vector<FSpot> Paced(const std::vector<FSpot>& Line)
	{
		std::vector<FSpot> Out;
		if (Line.size() < 2) { return Out; }
		Out.push_back(Line[0]);
		double Owed = 1.0;
		for (size_t K = 0; K + 1 < Line.size(); ++K)
		{
			const FSpot D = Line[K + 1] - Line[K];
			const double Long = Size(D);
			double Done = Owed;
			for (; Done <= Long; Done += 1.0) { Out.push_back(Line[K] + D * (Done / Long)); }
			Owed = Done - Long;
		}
		return Out;
	}

	/** Every point drawn toward the middle of its neighbours, Within on either side; the ends stay. */
	inline void Ease(std::vector<double>& Values, int Within)
	{
		const int Many = static_cast<int>(Values.size());
		std::vector<double> Sums(Values.size() + 1, 0.0);
		for (int K = 0; K < Many; ++K) { Sums[static_cast<size_t>(K) + 1] = Sums[static_cast<size_t>(K)] + Values[static_cast<size_t>(K)]; }
		for (int K = 0; K < Many; ++K)
		{
			const int Reach = std::min({ Within, K, Many - 1 - K });
			Values[static_cast<size_t>(K)] = (Sums[static_cast<size_t>(K + Reach) + 1] - Sums[static_cast<size_t>(K - Reach)]) / (2 * Reach + 1);
		}
	}
	inline void Ease(std::vector<FSpot>& Line, int Within)
	{
		std::vector<double> X, Y;
		for (const FSpot& Each : Line) { X.push_back(Each.X); Y.push_back(Each.Y); }
		Ease(X, Within);
		Ease(Y, Within);
		for (size_t K = 0; K < Line.size(); ++K) { Line[K] = { X[K], Y[K] }; }
	}

	/** Which way is to the right of a line there, a unit. */
	inline FSpot Abeam(const std::vector<FSpot>& Line, size_t K)
	{
		const FSpot D = Line[std::min(K + 2, Line.size() - 1)] - Line[K >= 2 ? K - 2 : 0];
		const double Long = std::max(Size(D), 1e-6);
		return { -D.Y / Long, D.X / Long };
	}

	/**
	 * The way of a lane through its points, which are where the rules' map has it, from the open ocean to the port. Wet says
	 * whether there is water at a place. The line is the one that the dots are drawn on, its corners eased for ships in company,
	 * and moved to the middle of the water where one shore is near.
	 */
	template <class TWet>
	FWay LayWay(const std::vector<FSpot>& Points, TWet&& Wet)
	{
		FWay Out;
		if (Points.size() < 2) { return Out; }
		std::vector<FSpot> Curve;
		for (size_t K = 0; K + 1 < Points.size(); ++K)
		{
			const FSpot P0 = Points[K > 0 ? K - 1 : 0], P1 = Points[K], P2 = Points[K + 1], P3 = Points[std::min(K + 2, Points.size() - 1)];
			const int Steps = std::clamp(static_cast<int>(std::ceil(Size(P2 - P1) / 2.0)), 2, 400);
			for (int S = 0; S < Steps; ++S)
			{
				const double T = static_cast<double>(S) / Steps;
				Curve.push_back((P1 * 2.0 + (P2 - P0) * T + (P0 * 2.0 - P1 * 5.0 + P2 * 4.0 - P3) * (T * T) + (P1 * 3.0 - P0 - P2 * 3.0 + P3) * (T * T * T)) * 0.5);
			}
		}
		Curve.push_back(Points.back());
		std::vector<FSpot> Line = Paced(Curve);
		if (Line.size() < 8) { return Out; }
		Ease(Line, 14);
		Line = Paced(Line);
		auto Sides = [&Wet](const std::vector<FSpot>& Of, size_t K, double& Left, double& Right)
		{
			const FSpot Beam = Abeam(Of, K);
			Left = Right = 0.0;
			if (!Wet(Of[K].X, Of[K].Y)) { return; }
			for (double* Side : { &Left, &Right })
			{
				const double Hand = Side == &Left ? -1.0 : 1.0;
				double Off = 1.0;
				while (Off <= RoomSeen && Wet(Of[K].X + Beam.X * Hand * Off, Of[K].Y + Beam.Y * Hand * Off)) { Off += 1.0; }
				*Side = Off - 1.0;
			}
		};
		for (int Pass = 0; Pass < 3; ++Pass)
		{
			std::vector<double> Shifts;
			for (size_t K = 0; K < Line.size(); ++K)
			{
				double Left, Right;
				Sides(Line, K, Left, Right);
				Shifts.push_back(0.5 * (Right - Left)); // (nothing where both shores are out of sight)
			}
			Ease(Shifts, 16);
			std::vector<FSpot> Moved = Line;
			for (size_t K = 0; K < Line.size(); ++K) { Moved[K] = Line[K] + Abeam(Line, K) * Shifts[K]; }
			Ease(Moved, 6);
			Line = Paced(Moved);
			if (Line.size() < 8) { return Out; }
		}
		Out.Laid = Out.At = Line;
		for (size_t K = 0; K < Line.size(); ++K)
		{
			// (the water all round, not only abeam: a cape lies ahead of a way that turns past it)
			double Least = 0.0;
			if (Wet(Line[K].X, Line[K].Y))
			{
				Least = RoomSeen;
				for (int A = 0; A < 16; ++A)
				{
					const double C = std::cos(A * Pi / 8.0), S = std::sin(A * Pi / 8.0);
					double Off = 1.0;
					while (Off <= Least && Wet(Line[K].X + C * Off, Line[K].Y + S * Off)) { Off += 1.0; }
					Least = std::min(Least, Off - 1.0);
				}
			}
			Out.Room.push_back(Least);
		}
		return Out;
	}

	/** How long a convoy is before and behind its middle, with its escorts. */
	constexpr double HalfLong = 18.0;

	/** The stretches of a way with room for a convoy: the broad ones first, and what is left between them where two columns can go. */
	inline void Stretch(FWay& Way)
	{
		Way.Stretches.clear();
		const int Many = static_cast<int>(Way.Room.size());
		std::vector<char> Taken(static_cast<size_t>(Many), 0);
		for (const bool bBroad : { true, false })
		{
			const double Wants = bBroad ? RoomBroad : RoomNarrow;
			int First = 0;
			while (First < Many)
			{
				while (First < Many && (Taken[static_cast<size_t>(First)] || Way.Room[static_cast<size_t>(First)] < Wants)) { ++First; }
				int Last = First;
				while (Last < Many && !Taken[static_cast<size_t>(Last)] && Way.Room[static_cast<size_t>(Last)] >= Wants) { ++Last; }
				if (Last - First >= Shortest + 2.0 * HalfLong)
				{
					Way.Stretches.push_back({ First + HalfLong, Last - 1 - HalfLong, bBroad });
					for (int K = First; K < Last; ++K) { Taken[static_cast<size_t>(K)] = 1; }
				}
				First = Last;
			}
		}
	}

	/** A fleet that lies on the water, and how much of it it covers. */
	struct FLying { FSpot At; double Reach = 11.0; };

	/** The way bent past the fleets that lie on it, to the side with more water, as far as the shores let it. */
	inline void PastFleets(FWay& Way, const std::vector<FLying>& Fleets)
	{
		Way.At = Way.Laid;
		if (Way.Laid.empty() || Fleets.empty()) { return; }
		std::vector<double> Shifts(Way.Laid.size(), 0.0);
		constexpr double Eases = 62.0; // (so far before and after them it begins and ends to give way)
		bool bAny = false;
		for (const FLying& Fleet : Fleets)
		{
			size_t Nearest = 0;
			double Least = 1e30;
			for (size_t K = 0; K < Way.Laid.size(); ++K)
			{
				const double D = Size(Way.Laid[K] - Fleet.At);
				if (D < Least) { Least = D; Nearest = K; }
			}
			const double Wants = Fleet.Reach + 9.5;
			if (Least >= Wants) { continue; }
			const FSpot Beam = Abeam(Way.Laid, Nearest), Off = Fleet.At - Way.Laid[Nearest];
			const double Lies = Off.X * Beam.X + Off.Y * Beam.Y; // (to the right of the way is more)
			const double Gives = Lies > 0.0 ? Lies - Wants : Lies + Wants;
			for (size_t K = 0; K < Way.Laid.size(); ++K)
			{
				const double Far = std::abs(static_cast<double>(K) - static_cast<double>(Nearest));
				if (Far < Eases)
				{
					const double Now = Gives * 0.5 * (1.0 + std::cos(Pi * Far / Eases));
					double& Shift = Shifts[K];
					Shift = Shift * Now >= 0.0 ? (std::abs(Now) > std::abs(Shift) ? Now : Shift) : Shift + Now;
					bAny = true;
				}
			}
		}
		if (!bAny) { return; }
		for (size_t K = 0; K < Way.Laid.size(); ++K)
		{
			const double Free = std::max(Way.Room[K] - RoomNarrow, 0.0);
			Shifts[K] = std::clamp(Shifts[K], -Free, Free);
		}
		Ease(Shifts, 10);
		for (size_t K = 0; K < Way.Laid.size(); ++K) { Way.At[K] = Way.Laid[K] + Abeam(Way.Laid, K) * Shifts[K]; }
	}

	// ---------------------------------------------------------------- a convoy ----

	enum EKind { Freighter = 0, Tanker = 1, Troopship = 2, Destroyer = 3 };
	/** How long each is over all, metres, as its file has it at the waterline. */
	inline double LongOf(int Kind) { return Kind == Tanker ? 144.0 : Kind == Troopship ? 179.0 : Kind == Destroyer ? 108.0 : 127.0; }

	/** A ship's place in the convoy: ahead of its middle, and to the right of it. */
	struct FBerth { int Kind = Freighter; double Ahead = 0.0, Right = 0.0; };

	struct FConvoy
	{
		std::vector<FBerth> Ships; // the merchantmen
		std::vector<FBerth> Guard; // and the destroyers round them
		int Marked = -1;           // the one a torpedo would strike: the last of an outer column, so that nobody runs into her as she stops
		int Side = 1;              // and from which side it would come: 1 from the right
	};

	/** Who sails in a convoy. bRaided: on a lane that submarines raid, where there are more escorts. */
	inline FConvoy Form(uint32_t Own, bool bBroad, bool bRaided)
	{
		FConvoy Out;
		const int Files = bBroad ? 3 : 2;
		const int Many = bBroad ? 7 + static_cast<int>(3.0 * Dice(Own, 1u)) : 4 + static_cast<int>(3.0 * Dice(Own, 1u)); // 7 to 9, or 4 to 6
		const int Deep = (Many + Files - 1) / Files;
		Out.Side = Dice(Own, 2u) < 0.5 ? -1 : 1;
		const int Large = static_cast<int>(Dice(Own, 3u) * 3.0) % Files; // the column that a troopship leads, if there is one
		const bool bTroops = Dice(Own, 4u) < 0.45;
		for (int K = 0; K < Many; ++K)
		{
			// (the last row is filled from the side that a torpedo would come from: a column without a last ship is on the other)
			const int Row = K / Files, Nth = K % Files, File = Out.Side > 0 ? Files - 1 - Nth : Nth;
			FBerth Berth;
			const double Roll = Dice(Own, 20u + static_cast<uint32_t>(K));
			Berth.Kind = bTroops && Row == 0 && File == Large ? Troopship : Roll < 0.34 ? Tanker : Freighter;
			Berth.Ahead = (0.5 * (Deep - 1) - Row) * Rows + 0.9 * (Dice(Own, 40u + static_cast<uint32_t>(K)) - 0.5) + (File % 2 == 1 ? 1.1 : 0.0);
			Berth.Right = (File - 0.5 * (Files - 1)) * Columns + 0.5 * (Dice(Own, 60u + static_cast<uint32_t>(K)) - 0.5);
			Out.Ships.push_back(Berth);
		}
		// (the outermost column on that side, its last ship)
		double Last = 1e9;
		for (int K = 0; K < Many; ++K)
		{
			const FBerth& Berth = Out.Ships[static_cast<size_t>(K)];
			if (Berth.Right * Out.Side > 0.4 * (Files - 1) * Columns && Berth.Ahead < Last) { Last = Berth.Ahead; Out.Marked = K; }
		}
		const double Van = 0.5 * (Deep - 1) * Rows, Wing = 0.5 * (Files - 1) * Columns;
		if (bBroad)
		{
			Out.Guard.push_back({ Destroyer, Van + 8.6, 0.0 });
			Out.Guard.push_back({ Destroyer, 0.6 + 2.0 * (Dice(Own, 80u) - 0.5), (Wing + 3.7) * Out.Side });
			if (bRaided) { Out.Guard.push_back({ Destroyer, -1.4 + 2.0 * (Dice(Own, 81u) - 0.5), -(Wing + 3.7) * Out.Side }); }
		}
		else
		{
			Out.Guard.push_back({ Destroyer, Van + 8.4, 0.0 });
			if (bRaided) { Out.Guard.push_back({ Destroyer, -Van - 3.0, (Wing + 3.3) * Out.Side }); }
		}
		return Out;
	}

	/** How many convoys sail a stretch at once: fewer where fewer get through. */
	inline int ManyOn(const FStretch& Of, double Flow)
	{
		const int Room = std::clamp(static_cast<int>((Of.To - Of.From) / Apart), 1, MostOnStretch);
		return Flow < 0.35 ? 1 : Flow < 0.7 ? std::min(Room, 2) : Room;
	}

	/** Where the Nth of a stretch's convoys is at a time: how far along the way its middle is, and the how manieth convoy it is. */
	inline double Along(const FStretch& Of, int Many, int Nth, double Time, uint32_t Seed, uint32_t& OutOwn)
	{
		const double Whole = Of.To - Of.From, Ran = Time * Pace + Whole * (static_cast<double>(Nth) / Many + Dice(Seed, 5u));
		const double Round = std::floor(Ran / Whole);
		OutOwn = Seed * 977u + static_cast<uint32_t>(Nth) * 131u + static_cast<uint32_t>(static_cast<long long>(Round)) * 7919u + 1u;
		return Of.From + (Ran - Round * Whole);
	}

	/** A ship's place on the map, and the way her bows point. */
	struct FLies { FSpot At; double Heads = 0.0; };

	inline FLies Berthed(const FSpot& Middle, double Heading, double Ahead, double Right)
	{
		const double C = std::cos(Heading), S = std::sin(Heading);
		return { { Middle.X + C * Ahead - S * Right, Middle.Y + S * Ahead + C * Right }, Heading };
	}

	/** An escort in her station: she weaves across it, as they did to listen all round. */
	inline FLies Weaves(const FSpot& Middle, double Heading, const FBerth& Berth, int Which, uint32_t Own, double Time)
	{
		const double Beat = 0.21 + 0.03 * Dice(Own, 90u + static_cast<uint32_t>(Which)), Phase = 2.0 * Pi * Dice(Own, 95u + static_cast<uint32_t>(Which));
		const double Wide = 1.15, Off = Wide * std::sin(Beat * Time + Phase), Goes = Wide * Beat * std::cos(Beat * Time + Phase);
		FLies Out = Berthed(Middle, Heading, Berth.Ahead, Berth.Right + Off);
		Out.Heads = Heading + std::atan2(Goes, Pace);
		return Out;
	}

	// ---------------------------------------------------------------- an attack on it ----

	constexpr double Beats = 0.1;       // the courses of the escorts are laid out so many seconds apart
	constexpr double TrackRuns = 3.6;   // a torpedo's speed on the map, units a second
	constexpr double Deep = 1.25;       // seconds from a depth charge's fall to its burst
	constexpr double RiseTakes = 2.4;   // from the last charge's burst to a U-boat's coming up
	constexpr double RollLasts = 9.5;   // and a U-boat that is blown up lies on the water so long, from her bows' breaking it

	/** A depth charge: it falls, the water over it jumps and goes white, and a column stands up. */
	struct FCharge { double Falls = 0.0; FSpot At; double Big = 1.0; };
	/** A torpedo's run: a white line on the water. */
	struct FTrack { FSpot From, To; double Fires = 0.0, Ends = 0.0; bool bHits = false; };

	/** A round that an escort fires at the U-boat on the water: which escort, when, and where it comes down. */
	struct FRound { size_t By = 0; double Fires = 0.0, Lands = 0.0; FSpot From, At; bool bHits = false; };

	/** How the ship that is struck lies on the water, or under it. */
	struct FWreck { FLies Lies; double List = 0.0, Trim = 0.0, Under = 0.0, Runs = 1.0; bool bGone = false; }; // (degrees: over to the side she was struck on, and down by the stern where Trim is more than nothing; metres; and how much of her way is on her)

	struct FStrike
	{
		bool bLaid = false;
		int Marked = -1, Kind = Freighter, Side = 1;
		double HitAt = 0.0, UnderAt = 0.0, Until = 0.0; // seconds from its beginning; Until: every escort is in her station again
		FLies Struck;     // where the ship was as it struck her
		double Stern = 1.0; // whether she goes down by the stern, or (less than nothing) by the bows
		double Leans = 16.0;
		FSpot Boat;       // the submarine, under water
		double BoatHeads = 0.0;
		bool bRises = false, bOil = false; // she is blown to the surface; or oil and air come up and nobody knows
		double RisesAt = 0.0;
		std::vector<FTrack> Tracks;
		std::vector<FCharge> Charges; // (each bursts Deep seconds after it falls)
		std::vector<FRound> Rounds;
		std::vector<std::vector<FLies>> Courses; // each escort's, a place every Beats seconds
		std::vector<double> Home;                // and when she is in her station again
	};

	/** Where the submarine is: she creeps off on her course as she is hunted. */
	inline FSpot BoatAt(const FStrike& Of, double Time)
	{
		const double Ran = 0.22 * std::max(0.0, std::min(Time, Of.bRises ? Of.RisesAt - RiseTakes : 1e9) - Of.HitAt);
		return { Of.Boat.X + std::cos(Of.BoatHeads) * Ran, Of.Boat.Y + std::sin(Of.BoatHeads) * Ran };
	}

	/** How the submarine lies that is blown up: her bows out of the water first, then level and awash, and down again by the stern. Under in metres, Trim in degrees (bows up is more). */
	struct FBoat { FLies Lies; double Trim = 0.0, List = 0.0, Under = 30.0; bool bSeen = false; };
	inline FBoat Risen(const FStrike& Of, double Time)
	{
		FBoat Out;
		const double Age = Time - Of.RisesAt;
		Out.Lies = { BoatAt(Of, Time), Of.BoatHeads };
		Out.bSeen = Of.bRises && Age > 0.0 && Age < RollLasts;
		if (!Out.bSeen) { return Out; }
		const double Up = Smooth(0.0, 1.3, Age), Falls = Smooth(1.5, 2.7, Age), Goes = Smooth(RollLasts - 3.6, RollLasts, Age);
		Out.Trim = 30.0 * Up * (1.0 - Falls) + 3.0 * std::sin(2.6 * Age) * Falls * (1.0 - Goes) + 26.0 * Smooth(0.0, 0.7, Goes);
		Out.List = 9.0 * Falls * (1.0 - 0.4 * Goes);
		Out.Under = Mix(34.0, 8.0, Up) + Mix(0.0, -7.0, Falls) + 46.0 * Goes * Goes;
		return Out;
	}

	/** How the ship that is struck lies at a time after it began. */
	inline FWreck Wrecked(const FStrike& Of, double Time)
	{
		FWreck Out;
		Out.Lies = Of.Struck;
		const double Age = std::max(Time - Of.HitAt, 0.0), Share = std::clamp(Age / std::max(Of.UnderAt - Of.HitAt, 0.1), 0.0, 1.0);
		constexpr double Carries = 5.0; // (the way comes off her)
		const double Ran = Pace * Carries * (1.0 - std::exp(-Age / Carries));
		Out.Runs = std::exp(-Age / Carries);
		const double Swings = 0.42 * Of.Side * Smooth(0.0, 9.0, Age); // (and her head falls off toward the side that is torn open)
		Out.Lies.Heads = Of.Struck.Heads + Swings;
		Out.Lies.At = Of.Struck.At + FSpot{ std::cos(Of.Struck.Heads + 0.5 * Swings), std::sin(Of.Struck.Heads + 0.5 * Swings) } * Ran;
		Out.List = Of.Leans * Smooth(0.0, 0.42, Share) + 5.5 * std::sin(2.4 * Age) * std::exp(-0.9 * Age);
		const double Down = Smooth(0.42, 1.0, Share), Long = LongOf(Of.Kind);
		Out.Trim = Of.Stern * (2.5 * Smooth(0.0, 0.4, Share) + 24.0 * Down);
		Out.Under = 2.6 * Smooth(0.05, 0.5, Share) + (0.5 * Long * std::sin(26.5 * Pi / 180.0) + 34.0) * std::pow(Down, 1.7);
		Out.bGone = Time >= Of.UnderAt;
		return Out;
	}

	/** An escort where she is at a time after it began: on her course, or in her station. */
	inline FLies Escort(const FStrike& Of, size_t Which, double Time, const FLies& Station)
	{
		if (!Of.bLaid || Which >= Of.Courses.size() || Of.Courses[Which].size() < 2 || Time >= Of.Home[Which] || Time < 0.0) { return Station; }
		const std::vector<FLies>& Course = Of.Courses[Which];
		const double K = std::clamp(Time / Beats, 0.0, static_cast<double>(Course.size() - 1) - 1e-6);
		const size_t N = static_cast<size_t>(K);
		const double T = K - static_cast<double>(N);
		return { Course[N].At + (Course[N + 1].At - Course[N].At) * T, Course[N].Heads + Turned(Course[N + 1].Heads - Course[N].Heads) * T };
	}

	/** How near a ship lies to another that reaches from one place to the next: by the lines of their keels. */
	inline double Past(const FLies& Ship, double Long, const FSpot& From, const FSpot& To)
	{
		const FSpot Way{ std::cos(Ship.Heads), std::sin(Ship.Heads) }, Line = To - From;
		const double Square = std::max(Line.X * Line.X + Line.Y * Line.Y, 1e-9);
		double Least = 1e9;
		for (const double Part : { -0.5, -0.25, 0.0, 0.25, 0.5 })
		{
			const FSpot Off = Ship.At + Way * (Part * Long * Metre) - From;
			Least = std::min(Least, Size(Off - Line * std::clamp((Off.X * Line.X + Off.Y * Line.Y) / Square, 0.0, 1.0)));
		}
		return Least;
	}

	/**
	 * An attack laid out from its beginning to its end. Middle(t) is where the convoy's middle is, and how it heads, t seconds after
	 * the beginning; Station(e, t) where an escort would be in her station then; Wet(x, y) whether there is free water at a place.
	 * Nothing (bLaid false) where there is no water for it.
	 */
	template <class TMiddle, class TStation, class TWet>
	FStrike PlanStrike(const FConvoy& Convoy, uint32_t Own, TMiddle&& Middle, TStation&& Station, TWet&& Wet)
	{
		FStrike Out;
		if (Convoy.Marked < 0 || Convoy.Guard.empty()) { return Out; }
		const FBerth& Mark = Convoy.Ships[static_cast<size_t>(Convoy.Marked)];
		Out.Marked = Convoy.Marked;
		Out.Kind = Mark.Kind;
		Out.Side = Convoy.Side;
		double Van = 0.0, Wing = 0.0;
		for (const FBerth& Each : Convoy.Ships) { Van = std::max(Van, Each.Ahead); Wing = std::max(Wing, std::abs(Each.Right)); }
		// ---- Where the submarine lies: abeam of the ship, a little before her, as far out as the water lets her.
		const FLies At0 = Middle(0.0);
		double Out0 = 0.0;
		for (const double Try : { 11.0 + 2.0 * Dice(Own, 101u), 9.0, 7.2 })
		{
			const FLies Lies = Berthed(At0.At, At0.Heads, Mark.Ahead + 4.0, Out.Side * (std::abs(Mark.Right) + Try));
			bool bFree = true;
			for (int A = 0; A < 8 && bFree; ++A) { bFree = Wet(Lies.At.X + 5.0 * std::cos(A * Pi / 4.0), Lies.At.Y + 5.0 * std::sin(A * Pi / 4.0)); }
			if (bFree) { Out0 = Try; Out.Boat = Lies.At; break; }
		}
		if (Out0 <= 0.0) { return Out; }
		Out.BoatHeads = At0.Heads + Out.Side * (0.55 + 0.5 * Dice(Own, 102u)); // (outward, away from the convoy)
		// ---- Her torpedoes: two, a little apart. The first of them strikes.
		const double Fires = 1.1;
		double Runs = 3.0;
		for (int K = 0; K < 6; ++K)
		{
			const FLies Then = Middle(Fires + Runs);
			Out.Struck = Berthed(Then.At, Then.Heads, Mark.Ahead, Mark.Right);
			Runs = Size(Out.Struck.At - Out.Boat) / TrackRuns;
		}
		Out.HitAt = Fires + Runs;
		{
			const FSpot Way = (Out.Struck.At - Out.Boat) * (1.0 / std::max(Size(Out.Struck.At - Out.Boat), 1e-6));
			const FSpot Side = Out.Struck.At - Way * 0.30; // (her side, not her middle)
			Out.Tracks.push_back({ Out.Boat, Side, Fires, Out.HitAt, true });
			// (the other passes astern of her, where nobody is: she is the last of her column)
			const FSpot Astern = Out.Struck.At - FSpot{ std::cos(Out.Struck.Heads), std::sin(Out.Struck.Heads) } * (0.5 * LongOf(Out.Kind) * Metre + 1.1 + 0.5 * Dice(Own, 103u)) - Out.Boat;
			const FSpot Goes = Astern * (1.0 / std::max(Size(Astern), 1e-6));
			const double Far = Size(Out.Struck.At - Out.Boat) * 1.12, Since = Fires + 0.55;
			Out.Tracks.push_back({ Out.Boat, Out.Boat + Goes * Far, Since, Since + Far / TrackRuns, false });
		}
		Out.UnderAt = Out.HitAt + 17.0 + 9.0 * Dice(Own, 106u) + (Out.Kind == Tanker ? 4.0 : 0.0);
		Out.Stern = Dice(Own, 107u) < 0.65 ? 1.0 : -1.0;
		Out.Leans = 11.0 + 13.0 * Dice(Own, 108u);
		const double Fate = Dice(Own, 109u);
		Out.bRises = Fate < 0.36;
		Out.bOil = Out.bRises || Fate < 0.62;
		// ---- Who hunts her: the nearest escort, and the next nearest behind her; any others stay with the convoy.
		const size_t Guards = Convoy.Guard.size();
		std::vector<size_t> Order;
		for (size_t E = 0; E < Guards; ++E) { if (Convoy.Guard[E].Right * Out.Side > -1.0) { Order.push_back(E); } }
		std::sort(Order.begin(), Order.end(), [&](size_t A, size_t B) { return Size(Station(A, 0.0).At - Out.Boat) < Size(Station(B, 0.0).At - Out.Boat); });
		if (Order.size() > 2) { Order.resize(2); }
		Out.Courses.assign(Guards, {});
		Out.Home.assign(Guards, 0.0);
		struct FHunter
		{
			size_t Which = 0;
			FLies Now;
			double Speed = Pace, Called = 0.0, Passed = -1.0, Joins = -1.0;
			bool bRound = false, bHome = false;
		};
		std::vector<FHunter> Hunters;
		for (const size_t E : Order)
		{
			FHunter Each;
			Each.Which = E;
			Each.Now = Station(E, 0.0);
			Each.Called = Out.HitAt + 1.0 + 0.7 * static_cast<double>(Hunters.size());
			Each.bRound = Convoy.Guard[E].Ahead > Van + 1.0; // (she lies ahead of the convoy: round its corner first)
			Hunters.push_back(Each);
		}
		constexpr double Longest = 122.0;
		for (double T = 0.0; T < Longest; T += Beats)
		{
			const FLies Then = Middle(T);
			const double Ca = std::cos(Then.Heads), Sa = std::sin(Then.Heads);
			const FSpot Front{ Ca, Sa }, Boat = BoatAt(Out, T);
			// (what she keeps clear of: every other ship, by three places along it)
			std::vector<FSpot> Others;
			auto Lies = [&Others](const FLies& Ship, double Long)
			{
				const FSpot Way{ std::cos(Ship.Heads), std::sin(Ship.Heads) };
				for (const double Part : { -0.36, 0.0, 0.36 }) { Others.push_back(Ship.At + Way * (Part * Long * Metre)); }
			};
			for (size_t K = 0; K < Convoy.Ships.size(); ++K)
			{
				const FBerth& Berth = Convoy.Ships[K];
				if (static_cast<int>(K) == Out.Marked && T >= Out.HitAt) { if (T < Out.UnderAt) { Lies(Wrecked(Out, T).Lies, LongOf(Berth.Kind)); } continue; }
				Lies(Berthed(Then.At, Then.Heads, Berth.Ahead, Berth.Right), LongOf(Berth.Kind));
			}
			for (size_t E = 0; E < Guards; ++E) { if (std::find(Order.begin(), Order.end(), E) == Order.end()) { Lies(Station(E, T), LongOf(Destroyer)); } }
			const size_t Fixed = Others.size();
			bool bAllHome = true;
			for (size_t Nth = 0; Nth < Hunters.size(); ++Nth)
			{
				FHunter& Her = Hunters[Nth];
				if (Her.bHome) { continue; }
				const FBerth& Berth = Convoy.Guard[Her.Which];
				std::vector<FLies>& Course = Out.Courses[Her.Which];
				const FLies Seat = Station(Her.Which, T);
				if (T < Her.Called) { Her.Now = Seat; Course.push_back(Her.Now); bAllHome = false; continue; }
				const FSpot From = Her.Now.At - Then.At;
				const double Ahead = From.X * Ca + From.Y * Sa, Right = (-From.X * Sa + From.Y * Ca) * Out.Side; // (Right: more is toward the submarine)
				const double Ran = Nth == 0 ? 0.0 : Hunters[0].Passed < 0.0 ? 1e9 : Hunters[0].Passed + 4.2; // (the second waits until the first's charges have gone up)
				FSpot Goal;
				double Wants = Sprint;
				bool bRuns = false; // (on her run she turns aside for nobody)
				if (Her.Passed < 0.0)
				{
					Goal = Boat;
					const double Off = Size(Boat - Her.Now.At);
					if (Her.bRound)
					{
						Goal = Berthed(Then.At, Then.Heads, Van + 7.0, Out.Side * (Wing + 5.0)).At;
						if (Right > Wing + 2.4) { Her.bRound = false; }
					}
					else if (T < Ran)
					{
						Goal = Boat + Front * 11.0; // (standing off)
						Wants = Size(Goal - Her.Now.At) < 4.0 ? 0.9 : Sprint;
					}
					else
					{
						bRuns = Off < 5.0;
						if (Off < 0.55 * Her.Speed + 0.75)
						{
							// She runs over her: a pattern of seven, three off her stern and two from either side, with the boat in the middle of it.
							const FSpot Way{ std::cos(Her.Now.Heads), std::sin(Her.Now.Heads) }, Beam{ -Way.Y, Way.X };
							for (int K = 0; K < 7; ++K)
							{
								static constexpr double Falls[7] = { 1.0, 1.32, 1.34, 1.75, 2.10, 2.12, 2.5 }, Throws[7] = { 0.0, 1.7, -1.7, 0.0, 1.8, -1.8, 0.0 };
								const uint32_t Which = 120u + static_cast<uint32_t>(Nth) * 20u + static_cast<uint32_t>(K);
								const double Stern = Her.Speed * Falls[K] - 1.7;
								Out.Charges.push_back({ T + Falls[K], Her.Now.At + Way * Stern + Beam * (Throws[K] + 0.4 * (Dice(Own, Which) - 0.5)), 0.85 + 0.4 * Dice(Own, Which + 10u) });
							}
							Her.Passed = T;
						}
					}
				}
				else if (T < Her.Passed + 2.6)
				{
					Goal = Her.Now.At + FSpot{ std::cos(Her.Now.Heads), std::sin(Her.Now.Heads) } * 6.0; // (straight on, out of her own charges)
				}
				else if (Out.bRises ? Hunters.back().Passed < 0.0 || T < Hunters.back().Passed + 2.5 + Deep + RiseTakes + RollLasts : T < Her.Passed + (Nth == 0 ? 12.5 : 7.5))
				{
					// (and round the place, listening; or, if she is coming up, until she is gone)
					const FSpot Off = Her.Now.At - Boat;
					const double Round = std::atan2(Off.Y, Off.X) + 0.75 * Out.Side, Ring = Nth == 0 ? 7.2 : 10.4;
					Goal = Boat + FSpot{ std::cos(Round), std::sin(Round) } * Ring;
					Wants = 1.25;
				}
				else
				{
					// Home: up the outside of the columns, and into her station from astern of it or from the side.
					const double Ber = Berth.Right * Out.Side;
					Goal = Seat.At + Front * 1.2;
					const bool bInside = Right < Wing + 2.4, bVan = Berth.Ahead > Van + 1.0, bRear = Berth.Ahead < -Van - 1.0;
					if (bVan && Ahead < Van + 6.0) { Goal = Berthed(Then.At, Then.Heads, std::max(Ahead + 5.0, Van + 7.0), Out.Side * (Wing + 7.0)).At; }
					else if (bRear && Ahead > -Van - 5.0 && !bInside) { Goal = Berthed(Then.At, Then.Heads, -Van - 7.0, Out.Side * (Wing + 5.0)).At; }
					else if (!bVan && !bRear && Right < Ber - 1.5) { Goal = Berthed(Then.At, Then.Heads, Ahead + 3.0, Out.Side * (Ber + 1.0)).At; }
					const double Off = Size(Seat.At - Her.Now.At);
					Wants = std::clamp(Pace + 0.32 * (Off - 0.4), 0.45, 1.75);
					if (Her.Joins < 0.0 && Off < 2.2 && std::abs(Turned(Her.Now.Heads - Seat.Heads)) < 0.5) { Her.Joins = T; }
				}
				FSpot To = Goal - Her.Now.At;
				To = To * (1.0 / std::max(Size(To), 1e-6));
				if (!bRuns && Her.Joins < 0.0)
				{
					// (she gives way to whoever is near where she will be in a second and a half)
					Others.resize(Fixed);
					for (size_t K = 0; K < Hunters.size(); ++K) { if (K != Nth) { Lies(Hunters[K].bHome ? Station(Hunters[K].Which, T) : Out.Courses[Hunters[K].Which].back(), LongOf(Destroyer)); } }
					const FSpot Way{ std::cos(Her.Now.Heads), std::sin(Her.Now.Heads) }, Soon = Her.Now.At + Way * (1.2 + 0.9 * Her.Speed);
					for (const FSpot& Other : Others)
					{
						for (const FSpot& Mine : { Soon, Her.Now.At })
						{
							const FSpot Away = Mine - Other;
							const double D = std::max(Size(Away), 1e-3);
							if (D < 4.2) { To = To + Away * ((4.2 - D) / 4.2 * 2.2 / D); }
						}
						const FSpot Off = Other - Her.Now.At;
						const double D = Size(Off);
						if (D < 3.6 && Off.X * Way.X + Off.Y * Way.Y > 0.6 * D) { Wants = std::min(Wants, 0.35); }
					}
				}
				// (and to the shore: she turns to the side where there is water)
				const double Course0 = std::atan2(To.Y, To.X), Sees = 2.4 + 2.0 * Her.Speed;
				double Steers = Course0;
				for (const double Aside : { 0.0, 0.5, -0.5, 1.0, -1.0, 1.6, -1.6, 2.3, -2.3 })
				{
					const double Way = Course0 + Aside, Soon = Her.Now.Heads + std::clamp(Turned(Way - Her.Now.Heads), -0.7, 0.7);
					if (Wet(Her.Now.At.X + Sees * std::cos(Way), Her.Now.At.Y + Sees * std::sin(Way)) && Wet(Her.Now.At.X + Sees * std::cos(Soon), Her.Now.At.Y + Sees * std::sin(Soon))) { Steers = Way; break; }
				}
				const double Turns = Turned(Steers - Her.Now.Heads), Most = std::max(Her.Speed, 0.5) / 3.1 * Beats;
				Her.Now.Heads += std::clamp(Turns, -Most, Most);
				Her.Speed += std::clamp(Wants - Her.Speed, -0.8 * Beats, 0.62 * Beats);
				Her.Now.At = Her.Now.At + FSpot{ std::cos(Her.Now.Heads), std::sin(Her.Now.Heads) } * (Her.Speed * Beats);
				if (!Wet(Her.Now.At.X, Her.Now.At.Y)) { return Out; }
				// (a shore may leave her no room to give way: then it is not done here)
				Others.resize(Fixed);
				for (size_t K = 0; K < Hunters.size(); ++K) { if (K != Nth) { Lies(Hunters[K].bHome ? Station(Hunters[K].Which, T) : Out.Courses[Hunters[K].Which].back(), LongOf(Destroyer)); } }
				for (size_t K = 0; K + 2 < Others.size(); K += 3) { if (Past(Her.Now, LongOf(Destroyer), Others[K], Others[K + 2]) < 0.85) { return Out; } }
				bAllHome = false;
				if (Her.Joins < 0.0) { Course.push_back(Her.Now); continue; }
				// (the last yards: she slides into it, and it is hers)
				const double In = Smooth(Her.Joins, Her.Joins + 5.0, T);
				Course.push_back({ Her.Now.At + (Seat.At - Her.Now.At) * In, Her.Now.Heads + Turned(Seat.Heads - Her.Now.Heads) * In });
				if (T >= Her.Joins + 5.0)
				{
					Her.bHome = true;
					Out.Home[Her.Which] = static_cast<double>(Course.size() - 1) * Beats;
					Out.Until = std::max(Out.Until, Out.Home[Her.Which]);
				}
			}
			if (bAllHome) { break; }
		}
		for (const FHunter& Her : Hunters) { if (!Her.bHome) { return Out; } }
		if (Out.Charges.empty()) { return Out; }
		std::sort(Out.Charges.begin(), Out.Charges.end(), [](const FCharge& A, const FCharge& B) { return A.Falls < B.Falls; });
		Out.RisesAt = Out.Charges.back().Falls + Deep + RiseTakes;
		Out.Until = std::max({ Out.Until, Out.UnderAt + 7.0, Out.RisesAt + RollLasts + 6.0 });
		Out.bLaid = true;
		// ---- If she is blown up: the escorts that hunt her fire on her while she lies there.
		for (size_t E = 0; Out.bRises && E < Guards; ++E)
		{
			if (Out.Courses[E].size() < 2) { continue; }
			for (uint32_t K = 0; K < 4; ++K)
			{
				const uint32_t Which = 200u + 10u * static_cast<uint32_t>(E) + K;
				FRound Each;
				Each.By = E;
				Each.Fires = Out.RisesAt + 2.3 + 1.25 * K + 0.5 * static_cast<double>(E);
				const FLies Ship = Escort(Out, E, Each.Fires, Station(E, Each.Fires));
				const FSpot Front{ std::cos(Ship.Heads), std::sin(Ship.Heads) }, Lies = BoatAt(Out, Each.Fires);
				Each.From = Ship.At + Front * (34.0 * Metre);
				const FSpot Off = Lies - Each.From;
				const double Far = std::max(Size(Off), 1e-6);
				if (Far > 26.0) { continue; }
				Each.Lands = Each.Fires + 0.25 + 0.02 * Far;
				Each.bHits = K == 3 || Dice(Own, Which) < 0.3;
				const FSpot Along = Off * (1.0 / Far), Beam{ -Along.Y, Along.X };
				Each.At = Lies + (Each.bHits ? Along * (-2.0 * Metre) : Along * (24.0 * Metre * (Dice(Own, Which + 100u) - 0.4)) + Beam * (26.0 * Metre * (Dice(Own, Which + 101u) - 0.5)));
				Out.Rounds.push_back(Each);
			}
		}
		std::sort(Out.Rounds.begin(), Out.Rounds.end(), [](const FRound& A, const FRound& B) { return A.Fires < B.Fires; });
		return Out;
	}
}
