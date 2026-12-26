#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "Campaign/MapSmoke.h"

/**
 * (Release 2, tc.Map.TrueRaid; Brian, 25 November 2026: the map and the battles "must visually WOW people"; 23 December:
 * "i want this to look like a 3d movie production".) A RAID OVER THE CAMPAIGN MAP AS A WAR FILM SHOWS IT. Three bombers
 * the size of a town flew out as one stiff piece, stopped in the air over the target, turned on the spot and flew
 * home, and nobody saw a bomb. Here nine fly in three groups (by night one behind another), each machine on its own:
 * it follows the leader's path through the air at its own distance behind him, leans into the turn when it comes to
 * it, and rises and sinks a little. The raid takes its time over the target and none on the way. The bombs are seen
 * to fall, and where each strikes there is a flash, thrown earth, dust that drifts off, and here and there a fire. A
 * raid that loses machines is seen to lose them.
 *
 * Plain numbers without Unreal, so that the cloud can check and draw them (Tools/map_raid). Lengths are the map's own
 * units; the raid's frame has its airfield at nothing, X along the way to the target and Y a quarter turn from it, to
 * the right of who flies out. Time is told as the raid's share, 0 at take-off and 1 when the last is home; how long
 * that lasts is the caller's (eleven seconds, `Lasts`). What a machine has of dice it keeps, so that a picture of a
 * moment is the same picture every time.
 */
namespace TheaterMapRaid
{
	constexpr int MostPlanes = 9, BombsEach = 5, MostBombs = MostPlanes * BombsEach, MostDown = 3, Guards = 4, Rivals = 4, Chutes = 4;
	constexpr double Lasts = 11.0; // seconds, as CampaignMapActor flies a raid
	constexpr double Turn = 3.14159265358979323846;
	constexpr double High = 11.5;  // the height the leader flies at over the target, as the searchlights know it
	constexpr double Falls = 1.0;  // seconds a bomb is seen to fall
	constexpr double DownIn = 2.7; // seconds from a bomber's falling out to its striking the ground

	struct FSpot { double X = 0.0, Y = 0.0, Z = 0.0; };
	inline FSpot operator+(const FSpot& A, const FSpot& B) { return FSpot{ A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
	inline FSpot operator-(const FSpot& A, const FSpot& B) { return FSpot{ A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
	inline FSpot operator*(const FSpot& A, double K) { return FSpot{ A.X * K, A.Y * K, A.Z * K }; }
	inline double Size(const FSpot& A) { return std::sqrt(A.X * A.X + A.Y * A.Y + A.Z * A.Z); }
	inline double Smooth(double A, double B, double X) { const double T = X <= A ? 0.0 : X >= B ? 1.0 : (X - A) / (B - A); return T * T * (3.0 - 2.0 * T); }
	inline double Mix(double A, double B, double T) { return A + (B - A) * T; }
	inline double Dice(uint32_t Own, uint32_t Which) { return static_cast<double>(TheaterMapSmoke::Throw(Own, Which)); }

	/** What is known of a raid before it is flown. */
	struct FAsk
	{
		double Leg = 60.0;    // from the airfield to the target
		double Wings = 3.8;   // one machine's wingspan, on the map
		double Town = 8.0;    // how far the target's houses reach from its middle
		int Planes = MostPlanes;
		bool bNight = false;  // one behind another, in no order
		bool bBombs = true;   // (fighters alone fly the same way and drop nothing)
		double Loss = 0.0;    // the share of the bombers likely to be lost
		double Late = 0.0;    // how many wingspans it flies behind another group of the same raid
		double Above = 0.0;   // and how many over it
		FSpot Rise;           // where the fighters that meet it come up from, in the raid's own frame
		bool bRiseFar = false; // (a field of their own some way off: a longer climb)
		uint32_t Seed = 1;
	};
	/** A machine's place: how far behind the leader along his path, how far to the right of it, and how far above. */
	struct FSeat { double Back = 0.0, Side = 0.0, Up = 0.0; uint32_t Own = 0; };
	struct FBomb
	{
		int Plane = 0;
		double Left = 0.0, Lands = 0.0; // when it leaves its bomber and when it strikes, as shares of the raid
		FSpot From, To;                 // (To.Z is nothing: the ground is the caller's)
	};
	struct FPlan
	{
		double Leg = 0.0, Wings = 0.0, Round = 0.0, Straight = 0.0, Bent = 0.0, Arc = 0.0, Total = 0.0;
		int Hand = 1; // the side it turns for home on: 1 right, -1 left
		double RunFrom = 0.0, RunTo = 0.0, Widest = 0.0, Broad = 0.0, FormsIn = 0.0, Climbs = 0.0, High = TheaterMapRaid::High, Last = 0.0;
		double SlowTo = 0.0, Bends = 0.0, BendsTo = 0.0; // (till when it takes its time; how far it has flown, and when, as it comes out of its turn for home)
		int Planes = 0, Bombs = 0, Down = 0, Trailing = -1; // (Trailing: the machine that is hit and smokes all the way home, if any)
		int Falling[MostDown] = {};
		double FallsAt[MostDown] = {}, FallsTo[MostDown] = {}; // (and to which side it breaks away: 1 right, -1 left)
		double FirstLands = 2.0;
		FSeat Seats[MostPlanes], Guard[Guards]; // the bombers, and the fighters that go with them
		FBomb Bomb[MostBombs];
		FSpot Rise;
		bool bRiseFar = false;
	};
	/** A machine at one moment: where it is, which way it points and which way its back is turned. */
	struct FPose
	{
		FSpot At, Ahead{ 1.0, 0.0, 0.0 }, Up{ 0.0, 0.0, 1.0 };
		double Grown = 1.0;  // its size: it is let grow as it leaves the airfield, and shrinks to it
		bool bShown = false;
		bool bFalling = false; // it has been shot down, and falls
	};

	/** The raid is over the target from here to here, as shares of it: where its pace is even and slow. */
	constexpr double SlowFrom = 0.30, SlowTo = 0.58; // (a group behind the first takes its time a little longer: FPlan::SlowTo)

	/**
	 * How far the leader has flown along his path. Even and slow over the target, a little faster round the turn, fast on the
	 * way out and home, gently off and on to the field.
	 */
	inline double Run(const FPlan& P, double Share)
	{
		const double Pace = (P.RunTo - P.RunFrom) / (P.SlowTo - SlowFrom);
		// (a curve through two points with a given slope at each; the slopes are held to three times its own, so that it never turns back)
		auto Between = [](double A, double B, double SlopeA, double SlopeB, double Span, double T)
		{
			const double Most = 3.0 * (B - A) / Span, SA = std::min(SlopeA, Most) * Span, SB = std::min(SlopeB, Most) * Span, T2 = T * T, T3 = T2 * T;
			return (2.0 * T3 - 3.0 * T2 + 1.0) * A + (T3 - 2.0 * T2 + T) * SA + (3.0 * T2 - 2.0 * T3) * B + (T3 - T2) * SB;
		};
		if (Share <= 0.0) { return 0.0; }
		if (Share < SlowFrom) { return Between(0.0, P.RunFrom, 0.35 * P.RunFrom / SlowFrom, Pace, SlowFrom, Share / SlowFrom); }
		if (Share < P.SlowTo) { return P.RunFrom + Pace * (Share - SlowFrom); }
		const double Bending = (P.Bends - P.RunTo) / (P.BendsTo - P.SlowTo), Homeward = (P.Total - P.Bends) / (1.0 - P.BendsTo), Out = 2.0 * Bending * Homeward / (Bending + Homeward);
		if (Share < P.BendsTo) { return Between(P.RunTo, P.Bends, Pace, Out, P.BendsTo - P.SlowTo, (Share - P.SlowTo) / (P.BendsTo - P.SlowTo)); }
		if (Share < 1.0) { return Between(P.Bends, P.Total, Out, 0.35 * Homeward, 1.0 - P.BendsTo, (Share - P.BendsTo) / (1.0 - P.BendsTo)); }
		return P.Total;
	}
	/** When the leader has flown so far. */
	inline double WhenAt(const FPlan& P, double Far)
	{
		double A = 0.0, B = 1.0;
		for (int K = 0; K < 40; ++K) { const double M = 0.5 * (A + B); (Run(P, M) < Far ? A : B) = M; }
		return 0.5 * (A + B);
	}

	/** How far into its turn a machine is, 0 to 1: a bomber takes a while to roll into it and out of it. */
	inline double Turns(const FPlan& P, double Far)
	{
		const double Ease = 0.55 * P.Round;
		return Smooth(P.Straight - Ease, P.Straight + Ease, Far) * (1.0 - Smooth(P.Straight + P.Arc - Ease, P.Straight + P.Arc + Ease, Far));
	}
	/** The path: straight out over the target and past it, a wide turn, and the straight line home. Way is the heading, from the way out toward the right. */
	inline void Along(const FPlan& P, double Far, double& X, double& Y, double& Way, double& Turning)
	{
		if (Far <= P.Straight) { X = Far; Y = 0.0; Way = 0.0; }
		else if (Far < P.Straight + P.Arc)
		{
			const double T = (Far - P.Straight) / P.Round;
			X = P.Straight + P.Round * std::sin(T); Y = P.Hand * P.Round * (1.0 - std::cos(T)); Way = P.Hand * T;
		}
		else
		{
			const double Left = Far - P.Straight - P.Arc;
			Way = P.Hand * P.Bent;
			X = P.Straight + P.Round * std::sin(P.Bent) + Left * std::cos(Way); Y = P.Hand * P.Round * (1.0 - std::cos(P.Bent)) + Left * std::sin(Way);
		}
		Turning = Turns(P, Far);
	}

	/** Whoever has this seat, at one moment. Loose: how far he weaves about it, in tenths of a wingspan (a bomber one, a fighter two). */
	inline FPose Seated(const FPlan& P, const FSeat& Seat, double Share, double Loose)
	{
		FPose Out;
		// (the last to take off are the last to land: at both ends of the flight the string is drawn together, or the
		// raid would be over before they were home)
		const double Lead = Run(P, Share), Far = Lead - Seat.Back * (1.0 - 0.85 * Smooth(P.Total - 1.6 * P.FormsIn - P.Last, P.Total, Lead));
		Out.bShown = Share > 0.0 && Share < 1.0 && Far > 0.0 && Far < P.Total - 0.02;
		const double At = std::min(std::max(Far, 0.0), P.Total);
		double X, Y, Way, Turning;
		Along(P, At, X, Y, Way, Turning);
		// It takes its place as it climbs away and leaves it as it lets down; a formation closes up in a turn.
		auto InPlace = [&](double S) { return Smooth(0.15 * P.FormsIn, 1.3 * P.FormsIn, S) * (1.0 - Smooth(P.Total - 1.3 * P.FormsIn, P.Total - 0.1 * P.FormsIn, S)); };
		const double Place = InPlace(At);
		const double Tight = std::min(1.0, 0.6 * P.Round / std::max(P.Broad, 0.01));
		auto Abreast = [&](double S) { return InPlace(S) * Seat.Side * Mix(1.0, Tight, Turns(P, S)); };
		const double Now = Share * Lasts, A = 6.2832 * Dice(Seat.Own, 11u), B = 6.2832 * Dice(Seat.Own, 12u);
		// (none is still in the air: it slides, sinks and rises by a tenth of its wings, each in its own time)
		const double Slide = 0.10 * Loose * P.Wings * std::sin(Now * (0.9 + 0.5 * Dice(Seat.Own, 13u)) + A), Rise = 0.07 * P.Wings * std::sin(Now * (1.1 + 0.6 * Dice(Seat.Own, 14u)) + B);
		const double Side = Abreast(At) + Place * Slide;
		const double Climb = Smooth(0.0, P.Climbs, At), Sink = 1.0 - Smooth(P.Total - P.Climbs, P.Total, At), Aloft = Climb * Sink;
		// (abreast of the leader as his way bends by and by: laid square to the very path, those on the outside would leap forward as the turn begins)
		const double Eases = 0.55 * P.Round;
		auto Bent = [&](double S) { const double T = std::max(S - P.Straight, 0.0); return P.Hand * (T < P.Arc ? 0.5 * T * T / P.Round : P.Bent * (T - 0.5 * P.Arc)); };
		const double Faces = (Bent(At + Eases) - Bent(At - Eases)) / (2.0 * Eases);
		Out.At = FSpot{ X - std::sin(Faces) * Side, Y + std::cos(Faces) * Side, 0.7 + (P.High - 0.7) * Aloft + Place * (Seat.Up + Rise) };
		// Its nose is up as it climbs and down as it lets down; its wings lie over in the turn, and rock a little.
		auto Lift = [&](double S) { return Smooth(0.0, P.Climbs, S) * (1.0 - Smooth(P.Total - P.Climbs, P.Total, S)); };
		const double Steep = 0.30 * std::tanh((P.High - 0.7) * (Lift(At + 0.4) - Lift(At - 0.4)) / 0.8 / 0.30);
		const double Glance = 0.4 * P.Round;
		const double Yaw = Faces + 0.035 * std::sin(Now * 0.8 + B) + 0.45 * std::tanh((Abreast(At + Glance) - Abreast(At - Glance)) / (2.0 * Glance) / 0.55); // (it points where it goes as it slides into its place, or in toward the others)
		const double Lean = P.Hand * 0.52 * Turning + (0.045 + 0.03 * Loose) * std::sin(Now * (1.3 + 0.5 * Dice(Seat.Own, 15u)) + A);
		const double CP = std::cos(std::atan(Steep)), SP = std::sin(std::atan(Steep));
		Out.Ahead = FSpot{ std::cos(Yaw) * CP, std::sin(Yaw) * CP, SP };
		// (its back leans toward the side it turns to: right of it is (-sin, cos))
		const FSpot Right{ -std::sin(Yaw), std::cos(Yaw), 0.0 }, Back{ -std::cos(Yaw) * SP, -std::sin(Yaw) * SP, CP };
		Out.Up = Back * std::cos(Lean) + Right * std::sin(Lean);
		Out.Grown = Mix(0.5, 1.0, Smooth(0.0, 0.7 * P.FormsIn, At) * (1.0 - Smooth(P.Total - 0.7 * P.FormsIn, P.Total, At)));
		return Out;
	}
	/** A bomber at one moment, before it is hit; and one of the fighters that guard it. */
	inline FPose Flown(const FPlan& P, int Plane, double Share) { return Seated(P, P.Seats[Plane], Share, 1.0); }
	inline FPose Guarded(const FPlan& P, int Which, double Share) { return Seated(P, P.Guard[Which], Share, 2.0); }
	/** Which of the machines lost it is, or -1. */
	inline int LostAs(const FPlan& P, int Plane) { for (int K = 0; K < P.Down; ++K) { if (P.Falling[K] == Plane) { return K; } } return -1; }

	/**
	 * A machine at one moment. One that is shot down burns, drops its nose and a wing, slides out of the formation and goes
	 * down in a steepening curve, rolling over as it goes; it is gone when it strikes.
	 */
	inline FPose Lost(const FPlan& P, int Plane, double FallsAt, double Out0, double Share)
	{
		const double Since = (Share - FallsAt) * Lasts, T = Since / DownIn;
		FPose Out = Flown(P, Plane, FallsAt);
		Out.bFalling = true;
		if (T >= 1.0) { Out.bShown = false; return Out; }
		const FPose Before = Flown(P, Plane, FallsAt - 0.004);
		const double Pace = Size(FSpot{ Out.At.X - Before.At.X, Out.At.Y - Before.At.Y, 0.0 }) / (0.004 * Lasts);
		const double Yaw0 = std::atan2(Out.Ahead.Y, Out.Ahead.X);
		// (its way bends outward, and what it loses of its height it loses ever faster)
		double X = 0.0, Y = 0.0;
		const int Steps = 24;
		for (int K = 0; K < Steps; ++K)
		{
			const double S = T * (K + 0.5) / Steps, Yaw = Yaw0 + Out0 * 1.15 * S * S, V = Pace * (1.0 - 0.35 * S);
			X += V * std::cos(Yaw) * T * DownIn / Steps; Y += V * std::sin(Yaw) * T * DownIn / Steps;
		}
		const double Height0 = Out.At.Z, Fell = std::pow(T, 2.1), Yaw = Yaw0 + Out0 * 1.15 * T * T;
		const double Dive = std::atan(Height0 * 2.1 * std::pow(std::max(T, 0.02), 1.1) / DownIn / std::max(Pace * (1.0 - 0.35 * T), 0.5)), Roll = Out0 * (0.9 * Smooth(0.0, 0.35, T) + 2.6 * Smooth(0.25, 1.0, T));
		Out.At = FSpot{ Out.At.X + X, Out.At.Y + Y, Height0 * (1.0 - Fell) };
		const double CP = std::cos(Dive), SP = -std::sin(Dive);
		Out.Ahead = FSpot{ std::cos(Yaw) * CP, std::sin(Yaw) * CP, SP };
		const FSpot Right{ -std::sin(Yaw), std::cos(Yaw), 0.0 }, Back{ -std::cos(Yaw) * SP, -std::sin(Yaw) * SP, CP };
		Out.Up = Back * std::cos(Roll) + Right * std::sin(Roll);
		return Out;
	}
	/** Any of the bombers at one moment, in its place or on its way down. */
	inline FPose Pose(const FPlan& P, int Plane, double Share)
	{
		const int Which = LostAs(P, Plane);
		return Which < 0 || Share <= P.FallsAt[Which] ? Flown(P, Plane, Share) : Lost(P, Plane, P.FallsAt[Which], P.FallsTo[Which], Share);
	}
	/** When a machine that is lost strikes the ground. */
	inline double Strikes(const FPlan& P, int Which) { return P.FallsAt[Which] + DownIn / Lasts; }

	/**
	 * A fighter that comes up to meet them. From its own field it climbs to the bombers; while they are over the target it
	 * goes round in a ring of its own that lies half over them and half beside them, high where it crosses them and low
	 * outside; and then it breaks away and goes home. Its ring is round and flown faster than the bombers fly, so that it
	 * never stands still in the air.
	 */
	/** Once round the ring, from its outermost point to that point again: nobody joins them or breaks away from the midst of them. */
	inline double RingPace(int Which) { return (2.25 + 0.06 * Which) * Lasts; }
	inline double LeavesAt(int Which) { return 0.57 + 0.04 * Which; }
	inline double JoinsAt(int Which) { return LeavesAt(Which) - 2.0 * Turn / RingPace(Which); }
	inline double MeetsFrom(const FPlan& P, int Which) { return JoinsAt(Which) - (P.bRiseFar ? 0.24 : 0.15); }
	inline double MeetsTo(const FPlan& P, int Which) { return LeavesAt(Which) + (P.bRiseFar ? 0.27 : 0.22); }
	inline FSpot MeetsRing(const FPlan& P, int Which, double Share)
	{
		const double W = P.Wings, Hand = Which % 2 == 0 ? 1.0 : -1.0, A = RingPace(Which) * (Share - LeavesAt(Which));
		// (it goes along with the middle of them on the line of their attack, and does not turn for home with them)
		const double Goes = P.RunFrom + (P.RunTo - P.RunFrom) * (Share - SlowFrom) / (P.SlowTo - SlowFrom) - 0.5 * (P.Seats[0].Back + P.Last);
		const double Ahead = 2.7 * std::sin(A) * W, Side = Hand * (2.1 + 2.7 * std::cos(A)) * W, Up = (0.70 - 0.85 * std::cos(A)) * W;
		return FSpot{ Goes + Ahead, Side, P.High + Up };
	}
	/**
	 * The way from a place in the air, flown through on a heading, to a field: round in a turn of this radius until the
	 * field lies ahead (after so many whole rounds), and straight there. Says how long it is, and where one is who has flown so much of it. (Flown the
	 * other way about it is the way up from the field.)
	 */
	inline double Breaks(const FSpot& From, double HX, double HY, const FSpot& Field, double Radius, int Rounds, double Far, double& OutX, double& OutY)
	{
		double Shortest = 1.0e30;
		for (int Side = -1; Side <= 1; Side += 2)
		{
			const double CX = From.X - Side * Radius * HY, CY = From.Y + Side * Radius * HX, DX = Field.X - CX, DY = Field.Y - CY, Off = std::sqrt(DX * DX + DY * DY);
			if (Off <= 1.001 * Radius) { continue; } // (it lies inside that turn, and so outside the other)
			const double Starts = std::atan2(From.Y - CY, From.X - CX), Ends = std::atan2(DY, DX) - Side * std::acos(Radius / Off);
			double Sweep = std::fmod(Side * (Ends - Starts), 2.0 * Turn);
			Sweep += 2.0 * Turn * (Rounds + (Sweep < 0.0 ? 1 : 0));
			const double Straight = std::sqrt(Off * Off - Radius * Radius), Long = Radius * Sweep + Straight;
			if (Long >= Shortest) { continue; }
			Shortest = Long;
			const double At = Starts + Side * std::min(Far / Radius, Sweep), Past = std::max(Far - Radius * Sweep, 0.0);
			OutX = CX + Radius * std::cos(At) - Side * std::sin(At) * Past; OutY = CY + Radius * std::sin(At) + Side * std::cos(At) * Past;
		}
		return Shortest;
	}
	inline FSpot MeetsAt(const FPlan& P, int Which, double Share)
	{
		const double Joins = JoinsAt(Which), Leaves = LeavesAt(Which);
		if (Share >= Joins && Share <= Leaves) { return MeetsRing(P, Which, Share); }
		// (up from its field and home to it are one and the same: the time to or from the ring, T, runs from 0 there to 1 at the field)
		const bool bComes = Share < Joins;
		const double At = bComes ? Joins : Leaves, Span = bComes ? Joins - MeetsFrom(P, Which) : MeetsTo(P, Which) - Leaves, T = std::min(std::fabs(Share - At) / Span, 1.0);
		const double Apart = P.bRiseFar ? 0.4 : 1.0; // (an airfield is a small place: they start and land close together on it)
		const FSpot Home = P.Rise + FSpot{ 1.1 * Apart * Which, -0.8 * Apart * Which, 0.0 }, Ring = MeetsRing(P, Which, At);
		const FSpot Going = (MeetsRing(P, Which, At + 0.001) - MeetsRing(P, Which, At - 0.001)) * ((bComes ? -1.0 : 1.0) / 0.002); // (a share, away from the ring)
		const double Fast = std::max(std::sqrt(Going.X * Going.X + Going.Y * Going.Y), 1.0e-6), HX = Going.X / Fast, HY = Going.Y / Fast;
		const double Radius = std::max(2.4 * P.Wings, Fast / Lasts / 4.5);
		double X = 0.0, Y = 0.0, Long = Breaks(Ring, HX, HY, Home, Radius, 0, 0.0, X, Y);
		const int Rounds = 2.6 * Long < Fast * Span ? 1 : 0; // (a field close by: once round over it, or it would have to stop in the air)
		if (Rounds > 0) { Long = Breaks(Ring, HX, HY, Home, Radius, Rounds, 0.0, X, Y); }
		const double Off = std::min(Fast * Span, 3.0 * Long), Slows = 0.5 * Long, T2 = T * T, T3 = T2 * T;
		Breaks(Ring, HX, HY, Home, Radius, Rounds, std::min((T3 - 2.0 * T2 + T) * Off + (3.0 * T2 - 2.0 * T3) * Long + (T3 - T2) * Slows, Long), X, Y);
		// (it is under them soon after it leaves the ring, and comes up from under them late: it does not cross their formation)
		const double Since = T * Span * Lasts, Steep = Going.Z / Lasts;
		const double Under = 1.3 * P.Wings * Smooth(0.0, 0.6, Since) * (1.0 - Smooth(0.3, 0.7, T));
		return FSpot{ X, Y, std::max(Mix(Ring.Z + Steep * Since * std::exp(-Since / 0.35), Home.Z, Smooth(0.0, 0.7, T)) - Under, std::min(Home.Z, 0.5)) };
	}
	inline FPose Meets(const FPlan& P, int Which, double Share)
	{
		FPose Out;
		const double Step = 0.004, Wide = 0.018, From = MeetsFrom(P, Which), To = MeetsTo(P, Which), Mid = std::min(std::max(Share, From + Wide), To - Wide);
		Out.bShown = Share > From && Share < To;
		Out.At = MeetsAt(P, Which, Share);
		const FSpot Going = MeetsAt(P, Which, Mid + Step) - MeetsAt(P, Which, Mid - Step);
		const double Long = Size(Going), Flat = std::sqrt(Going.X * Going.X + Going.Y * Going.Y);
		if (Flat > 1.0e-6)
		{
			Out.Ahead = Going * (1.0 / Long);
			// (it lies over as hard as it turns, to the side it turns to, and never on its back)
			const FSpot& F = Out.Ahead;
			const FSpot Right{ -Going.Y / Flat, Going.X / Flat, 0.0 }, Back{ -F.X * F.Z * Long / Flat, -F.Y * F.Z * Long / Flat, Flat / Long };
			const FSpot Bends = MeetsAt(P, Which, Mid + Wide) + MeetsAt(P, Which, Mid - Wide) - MeetsAt(P, Which, Mid) * 2.0;
			const double Lean = 1.25 * std::tanh((Bends.X * Right.X + Bends.Y * Right.Y) / (0.70 * P.Wings));
			Out.Up = Back * std::cos(Lean) + Right * std::sin(Lean);
		}
		Out.Grown = Smooth(From, From + 0.03, Share) * (1.0 - Smooth(To - 0.03, To, Share));
		return Out;
	}
	/** While they are among the bombers, and the guns fire on both sides. */
	inline bool Engaged(double Share) { return Share > 0.31 && Share < 0.66; }

	/** A bomb in the air: it keeps its bomber's way, noses over and falls ever faster. */
	inline FSpot BombAt(const FBomb& B, double Share, FSpot& Points)
	{
		const double T = std::min(std::max((Share - B.Left) / std::max(B.Lands - B.Left, 1.0e-6), 0.0), 1.0);
		const double X = Mix(B.From.X, B.To.X, T), Y = Mix(B.From.Y, B.To.Y, T), Z = B.From.Z * (1.0 - std::pow(T, 1.8));
		Points = FSpot{ B.To.X - B.From.X, B.To.Y - B.From.Y, -B.From.Z * 1.8 * std::pow(std::max(T, 0.001), 0.8) };
		const double Long = std::max(Size(Points), 1.0e-6);
		Points = Points * (1.0 / Long);
		return FSpot{ X, Y, Z };
	}

	inline FPlan Plan(const FAsk& Ask)
	{
		FPlan P;
		P.Leg = std::max(Ask.Leg, 4.0); P.Wings = Ask.Wings;
		// (over a short hop there is no room for nine: they would be wider than their way is long)
		P.Planes = std::min(std::max(Ask.Planes, 1), P.Leg >= 13.0 * P.Wings ? MostPlanes : P.Leg >= 7.0 * P.Wings ? 6 : 3);
		P.Hand = Dice(Ask.Seed, 1u) < 0.5 ? 1 : -1;
		// The seats, in wingspans: a leading three, three above them to the right and three below to the left, each
		// three a leader with one behind either wing. By night there is no formation: one after another, at no even distance.
		P.Rise = Ask.Rise; P.bRiseFar = Ask.bRiseFar;
		static const double Day[MostPlanes][3] = { { 0.0, 0.0, 0.0 }, { 0.72, 0.86, 0.06 }, { 0.72, -0.86, 0.05 }, { 1.62, 1.92, 0.46 }, { 2.34, 1.06, 0.52 }, { 2.34, 2.78, 0.51 }, { 1.80, -1.96, -0.42 }, { 2.52, -1.10, -0.37 }, { 2.52, -2.82, -0.38 } };
		for (int K = 0; K < P.Planes; ++K)
		{
			FSeat& Seat = P.Seats[K];
			Seat.Own = Ask.Seed * 7919u + static_cast<uint32_t>(K) * 131u + 5u;
			if (Ask.bNight)
			{
				Seat.Back = K == 0 ? 0.0 : (0.80 * K + 0.25 * (Dice(Seat.Own, 2u) - 0.5)) * Ask.Wings;
				Seat.Side = K == 0 ? 0.0 : 2.6 * (Dice(Seat.Own, 3u) - 0.5) * Ask.Wings;
				Seat.Up = K == 0 ? 0.0 : 0.9 * (Dice(Seat.Own, 4u) - 0.6) * Ask.Wings;
			}
			else
			{
				Seat.Back = (Day[K][0] + (K == 0 ? 0.0 : 0.16 * (Dice(Seat.Own, 2u) - 0.5))) * Ask.Wings;
				Seat.Side = (Day[K][1] + (K == 0 ? 0.0 : 0.12 * (Dice(Seat.Own, 3u) - 0.5))) * Ask.Wings;
				Seat.Up = Day[K][2] * Ask.Wings;
			}
			P.Widest = std::max(P.Widest, std::fabs(Seat.Side));
		}
		// (a short hop: the string behind the leader is drawn together, or its last would still stand on the field as he bombs)
		const double Tail = P.Seats[P.Planes - 1].Back, Room = 0.42 * P.Leg;
		if (Tail > Room) { for (int K = 0; K < P.Planes; ++K) { P.Seats[K].Back *= Room / Tail; } }
		const double Deepest = P.Seats[P.Planes - 1].Back; // (from the first of them to the last)
		// (another group of the same raid flies behind the first, every machine of it by the same)
		const double Late = std::min(std::max(Ask.Late, 0.0) * Ask.Wings, 0.30 * P.Leg);
		for (int K = 0; K < P.Planes; ++K) { P.Seats[K].Back += Late; }
		P.Last = P.Seats[P.Planes - 1].Back;
		// The fighters that guard them: two pairs, outside the formation on either side and above it.
		for (int K = 0; K < Guards; ++K)
		{
			FSeat& Seat = P.Guard[K];
			Seat.Own = Ask.Seed * 6007u + static_cast<uint32_t>(K) * 89u + 3u;
			Seat.Back = Late + (0.25 + 0.75 * (K % 2)) * Ask.Wings;
			Seat.Side = (K < 2 ? 1.0 : -1.0) * (P.Widest + (0.60 + 0.65 * (K % 2)) * Ask.Wings);
			Seat.Up = (0.85 + 0.40 * (K % 2)) * Ask.Wings;
		}
		P.FormsIn = std::min(std::max(24.0, 0.15 * P.Leg), 0.36 * P.Leg);
		P.Climbs = std::min(42.0, 0.5 * P.Leg);
		// (a short hop has no room to climb so high)
		P.High = 0.7 + (TheaterMapRaid::High - 0.7 + Ask.Above * Ask.Wings) * std::min(1.0, P.Climbs / 20.0);
		// The way: past the target by a little, round in a wide turn, and home along the straight line to the field.
		P.Broad = Ask.bNight ? P.Widest : P.Widest + 1.25 * Ask.Wings; // (with their fighters; none go by night)
		P.Round = std::min(std::max({ 0.2 * P.Leg, std::min(1.2 * P.Broad, 0.45 * P.Leg), 3.5 }), 20.0);
		P.Straight = P.Leg + std::max(0.35 * P.Round, 0.45 * Ask.Town);
		P.Bent = Turn + 2.0 * std::atan2(P.Round, P.Straight);
		P.Arc = P.Round * P.Bent;
		P.Total = 2.0 * P.Straight + P.Arc;
		// Over the target the pace is about three and a half wingspans a second, or what a short way has room for.
		const double Slow = std::min(0.9 * P.Leg, 3.6 * Ask.Wings * (SlowTo - SlowFrom) * Lasts), Pace = Slow / ((SlowTo - SlowFrom) * Lasts); // (Pace: map units a second)
		// (a group behind the first goes on at that pace till it has dropped its own bombs; it turns with the rest of them)
		P.SlowTo = SlowTo + std::min(0.7 * (Ask.bNight ? P.Last : Late) / Pace / Lasts, Ask.bNight ? 0.09 : 0.05);
		P.RunFrom = P.Leg - 0.66 * Slow; P.RunTo = P.RunFrom + Pace * (P.SlowTo - SlowFrom) * Lasts;
		P.Bends = std::max(P.Straight + P.Arc + 0.6 * P.Round, P.RunTo + 0.4 * P.Arc);
		P.BendsTo = P.SlowTo + 0.12 * std::min(1.0, 0.25 + 0.75 * (P.Bends - P.RunTo) / P.Arc);
		// The bombs: the leader drops first and the rest on his, a stick from each. By night each drops as it comes over.
		if (Ask.bBombs)
		{
			const double Between = 0.105, Thrown = 0.9 * Pace * Falls, Stick = Between * Pace * (BombsEach - 1), Deep = Ask.bNight ? 0.0 : 0.5 * Deepest;
			const double Drop = P.Leg + Deep - Thrown - 0.5 * Stick, Squeeze = std::min(1.0, 1.1 * std::max(Ask.Town, 3.0) / std::max(P.Widest, 0.01));
			for (int K = 0; K < P.Planes; ++K)
			{
				const FSeat& Seat = P.Seats[K];
				const double First = WhenAt(P, Drop + (Ask.bNight ? Seat.Back : Late)) + (K == 0 ? 0.0 : Ask.bNight ? 0.02 * (Dice(Seat.Own, 31u) - 0.5) : 0.006 + 0.014 * Dice(Seat.Own, 31u));
				for (int J = 0; J < BombsEach; ++J)
				{
					FBomb& B = P.Bomb[P.Bombs++];
					const uint32_t Own = Seat.Own * 53u + static_cast<uint32_t>(J);
					B.Plane = K;
					B.Left = First + J * Between / Lasts;
					const FPose Then = Flown(P, K, B.Left);
					B.From = Then.At; B.From.Z -= 0.10 * Ask.Wings;
					B.Lands = B.Left + Falls * (0.95 + 0.10 * Dice(Own, 1u)) / Lasts;
					B.To = FSpot{ B.From.X + Thrown * (0.96 + 0.08 * Dice(Own, 2u)) + 1.0 * (Dice(Own, 3u) - 0.5), B.From.Y * Squeeze + 1.3 * (Dice(Own, 4u) - 0.5), 0.0 };
					P.FirstLands = std::min(P.FirstLands, B.Lands);
				}
			}
			// The machines it loses: of nine, as many as the rules expect to be lost, and never all that are drawn.
			const int Fewer = std::min(std::min(static_cast<int>(Ask.Loss * P.Planes + 0.5), static_cast<int>(MostDown)), P.Planes - 2);
			for (int K = 0; K < Fewer; ++K)
			{
				// Never the leader, and no machine twice. The first falls as they come up to the target, under the guns, the others after it; each
				// when its bombs are gone, and to the side where it goes clear of the rest. (Of all that are left, dice say who is asked first.)
				int Best = -1;
				double Clear = -1.0, BestAt = 0.0, BestTo = 1.0;
				for (int J = 0; J < P.Planes - 1 && Clear < 0.55; ++J)
				{
					const int Which = 1 + (static_cast<int>(Dice(Ask.Seed, 41u + K) * (P.Planes - 1.001)) + J) % (P.Planes - 1);
					if (LostAs(P, Which) >= 0) { continue; }
					const double At = std::max(K == 0 ? 0.475 + 0.02 * Dice(Ask.Seed, 51u) : 0.52 + 0.035 * K + 0.02 * Dice(Ask.Seed, 51u + K), P.Bomb[(Which + 1) * BombsEach - 1].Left + 0.006);
					for (int Side = -1; Side <= 1; Side += 2)
					{
						double Least = 1.0e9;
						for (int S = 1; S <= 34; ++S)
						{
							const double Then = At + S * 0.022 * DownIn / Lasts;
							const FSpot Its = Lost(P, Which, At, Side, Then).At;
							for (int M = 0; M < P.Planes; ++M) { if (M != Which) { Least = std::min(Least, Size(Its - Pose(P, M, Then).At) / Ask.Wings); } }
						}
						if (Least > Clear) { Clear = Least; Best = Which; BestAt = At; BestTo = Side; }
					}
				}
				P.Falling[K] = Best; P.FallsAt[K] = BestAt; P.FallsTo[K] = BestTo;
				++P.Down;
			}
			if (Ask.Loss >= 0.03 && P.Planes > 1)
			{
				int Which = 1 + static_cast<int>(Dice(Ask.Seed, 61u) * (P.Planes - 1.001));
				while (LostAs(P, Which) >= 0) { Which = 1 + Which % (P.Planes - 1); }
				P.Trailing = Which;
			}
		}
		return P;
	}

	/**
	 * The men who get out of a machine that is lost, each on his parachute: Which of four; where it hangs, without the
	 * wind (the caller lets that carry it so many seconds, Aged), and how plainly it is seen, nothing for one not open yet.
	 */
	inline double Chute(const FPlan& P, int Down, int Which, double Share, FSpot& At, double& Aged)
	{
		const double Opens = P.FallsAt[Down] + (0.16 + 0.12 * Which + 0.05 * Dice(P.Seats[P.Falling[Down]].Own, 81u + Which)) * DownIn / Lasts;
		Aged = (Share - Opens) * Lasts;
		if (Aged <= 0.0 || Aged >= 6.0) { return 0.0; }
		At = Pose(P, P.Falling[Down], Opens).At;
		At.Z = std::max(At.Z - 0.9 * Aged, 0.4);
		return Smooth(0.0, 0.35, Aged) * (1.0 - Smooth(4.0, 6.0, Aged));
	}

	/** When the machine that is hit begins to smoke. */
	constexpr double TrailsFrom = 0.46;

	// ---- Where a bomb strikes. ----

	enum EKindOfPuff { Billow = 0, Glow = 1 }; // a picture of the sheet of billows, or a soft round light

	/**
	 * A bomb's burst at an age in seconds: the flash, a ball of fire that is smoke in half a second, earth thrown up and
	 * falling, and dust that spreads along the ground and goes off with the wind. Seven seconds and it is gone; it thins
	 * all that while and never stops at once. `Puff(kind, along the wind, across it, up, radius, red, green, blue, alpha,
	 * worn, own)`, in the burst's own measure (a bomb's is about one map unit). Whole: how much of its finer half is drawn,
	 * 1 near by, 0 from high up.
	 */
	constexpr double BurstLasts = 7.0;
	template <class TPuff>
	void Burst(double Age, uint32_t Own, double Whole, TPuff&& Puff)
	{
		if (Age < 0.0 || Age >= BurstLasts) { return; }
		const double Big = 0.8 + 0.5 * Dice(Own, 1u);
		// Earth and brick, thrown up in a crown and hanging: brown and dark, paler as it thins.
		const double Gone = 1.0 - Smooth(2.2, BurstLasts, Age), Drift = 0.42 * std::pow(Age, 1.15);
		const double Pale = Smooth(0.3, 4.0, Age);
		const int Skirts = Whole > 0.0 ? 3 : 1;
		for (int K = 0; K < Skirts; ++K)
		{
			// (the dust along the ground first: the rest stands on it)
			const double A = 6.2832 * (static_cast<double>(K) / 3.0 + 0.2 * Dice(Own, 20u + K)), Out = Big * (0.35 + 0.95 * (1.0 - std::exp(-2.2 * Age)));
			const double Alpha = 0.62 * Smooth(0.03, 0.22, Age) * Gone * Gone * (K > 0 ? Whole : 1.0);
			Puff(Billow, Out * std::cos(A) + 0.8 * Drift, Out * std::sin(A), 0.30 * Big + 0.05 * Age, Big * (0.75 + 1.15 * (1.0 - std::exp(-1.4 * Age))), Mix(0.36, 0.46, Pale), Mix(0.31, 0.41, Pale), Mix(0.25, 0.35, Pale), Alpha, std::min(1.0, 0.25 + Age / 6.0), Own * 7u + 200u + K);
		}
		const int Crown = Whole > 0.0 ? 4 : 2;
		for (int K = 0; K < Crown; ++K)
		{
			const double A = 6.2832 * Dice(Own, 30u + K), Tall = Big * (0.9 + 0.62 * K) * (0.8 + 0.4 * Dice(Own, 40u + K));
			const double Up = Tall * (1.0 - std::exp(-4.2 * Age)) - 0.10 * Tall * std::min(Age, 3.0) * 0.6, Aside = 0.28 * Big * (1.0 - std::exp(-3.0 * Age));
			const double Radius = Big * (0.40 + 0.62 * (1.0 - std::exp(-1.7 * Age)) + 0.06 * Age) * (1.0 - 0.10 * K);
			const double Alpha = 0.95 * Smooth(0.0, 0.08, Age) * Gone * (K > 1 ? Whole : 1.0);
			Puff(Billow, Aside * std::cos(A) + Drift * (0.7 + 0.25 * K), Aside * std::sin(A), std::max(Up, 0.2 * Big), Radius, Mix(0.15, 0.40, Pale), Mix(0.125, 0.36, Pale), Mix(0.10, 0.315, Pale), Alpha, std::min(1.0, 0.05 + Age / 5.5), Own * 7u + 300u + K);
		}
		// The fire in it, smoke within half a second. Each part of it cools by its own clock, through orange to brown: one
		// colour going from orange to red all over read as a painted ball, and red as no fire is. And soot rolls out over it.
		if (Age < 0.6)
		{
			for (int K = 0; K < 2; ++K)
			{
				const double Hot = 1.0 - Smooth(0.06, 0.50, Age * (K == 0 ? 1.0 : 1.45)), Glare = Hot * std::sqrt(Hot);
				Puff(Billow, 0.22 * Big * (K == 0 ? -1.0 : 1.0), 0.1 * Big, Big * (0.35 + 1.5 * Age + 0.25 * K), Big * (0.42 + 0.85 * Age), Mix(0.12, 2.0, Glare), Mix(0.10, 1.0, Glare * Hot), Mix(0.08, 0.32, Glare * Glare), 0.95 * Smooth(0.0, 0.03, Age) * (1.0 - Smooth(0.28, 0.60, Age)), 0.12 + 0.5 * Age, Own * 7u + 400u + K);
			}
			for (int K = 0; Whole > 0.0 && K < 2; ++K)
			{
				const double A = 6.2832 * Dice(Own, 50u + K);
				Puff(Billow, Big * (0.30 * std::cos(A) + 0.1), Big * 0.30 * std::sin(A), Big * (0.30 + 1.7 * Age + 0.45 * K), Big * (0.20 + 0.95 * Age), 0.10, 0.085, 0.07, 0.85 * Whole * Smooth(0.08, 0.26, Age) * (1.0 - Smooth(0.40, 0.60, Age)), 0.1 + 0.6 * Age, Own * 7u + 600u + K);
			}
		}
		// The flash: a ragged white-hot heart in a short glow. (A round disc of light read as a cotton ball.)
		if (Age < 0.20)
		{
			const double Left = 1.0 - Age / 0.20;
			Puff(Glow, 0.0, 0.0, 0.35 * Big, Big * (1.9 + 5.0 * Age), 1.0, 0.42, 0.10, 0.34 * Left, 0.0, 0u);
			for (int K = 0; K < 2; ++K) { Puff(Billow, 0.16 * Big * (K == 0 ? -1.0 : 1.0), 0.08 * Big, Big * (0.38 + 0.8 * Age), Big * (0.50 + 1.6 * Age) * (K == 0 ? 1.0 : 0.72), 2.6, Mix(1.0, 2.1, Left), Mix(0.25, 1.15, Left), std::sqrt(Left), 0.0, Own * 7u + 500u + K); }
		}
	}
	/**
	 * So many bursts are drawn whole, the youngest; those before them lose their finer half little by little as new ones come,
	 * and never at once.
	 */
	constexpr int MostWhole = 48;
	inline double WholeOf(int Younger) { return 1.0 - Smooth(0.5 * MostWhole, 1.25 * MostWhole, static_cast<double>(Younger)); }
	/**
	 * The same in the sea: a white column that stands up and falls back, the water thrown out all round its foot, a mist that
	 * drifts off from it, and the patch of broken water it leaves.
	 */
	constexpr double SplashLasts = 5.0;
	template <class TPuff>
	void Splash(double Age, uint32_t Own, bool bClose, TPuff&& Puff)
	{
		if (Age < 0.0 || Age >= SplashLasts) { return; }
		const double Big = 0.8 + 0.5 * Dice(Own, 1u), Stands = Smooth(0.0, 0.12, Age) * (1.0 - Smooth(0.9, 2.3, Age));
		// (the foam lies on the water, and thins as it spreads)
		for (int K = 0; K < 3; ++K)
		{
			const double Way = 2.094 * K + 6.2832 * Dice(Own, 2u), Off = Big * (0.28 + 0.16 * Age);
			Puff(Billow, Off * std::cos(Way), Off * std::sin(Way), 0.08 * Big, Big * (0.55 + 0.30 * Age), 0.80, 0.86, 0.88, 0.72 * Smooth(0.0, 0.25, Age) * (1.0 - Smooth(1.2, SplashLasts, Age)), std::min(1.0, 0.3 + 0.2 * Age), Own * 7u + 200u + K);
		}
		// (the column: broad at its foot, torn at its head)
		const int Tall = bClose ? 6 : 3;
		const double Falls0 = 1.0 - 0.75 * Smooth(0.7, 2.2, Age);
		for (int K = 0; K < Tall; ++K)
		{
			const double T = static_cast<double>(K) / (Tall - 1), Up = Big * 3.5 * T * (1.0 - std::exp(-6.0 * Age)) * Falls0;
			Puff(Billow, 0.20 * Big * (Dice(Own, 30u + K) - 0.5) + 0.25 * T * Age, 0.20 * Big * (Dice(Own, 40u + K) - 0.5), Up + 0.25 * Big, Big * (0.66 - 0.36 * T + 0.24 * Age), 0.90, 0.95, 0.97, 0.95 * Stands * (1.0 - 0.35 * T), std::min(1.0, 0.10 + 0.4 * Age), Own * 7u + 300u + K);
		}
		if (!bClose) { return; }
		// (what is thrown out goes up and falls back, each its own way)
		for (int K = 0; K < 7; ++K)
		{
			const double Way = 6.2832 * (K + 0.7 * Dice(Own, 50u + K)) / 7.0, Goes = 0.9 + 0.9 * Dice(Own, 60u + K), Rises = 2.6 + 1.5 * Dice(Own, 70u + K);
			const double Off = Big * (0.25 + Goes * Age), Up = Big * (0.15 + Rises * Age - 2.4 * Age * Age);
			const double BackAt = (Rises + std::sqrt(Rises * Rises + 1.44)) / 4.8; // (it is back in the water then, and has thinned all the way down)
			if (Up <= 0.0 || Age >= BackAt) { continue; }
			Puff(Billow, Off * std::cos(Way), Off * std::sin(Way), Up, Big * (0.17 + 0.17 * Age), 0.92, 0.97, 0.99, 0.85 * Smooth(0.0, 0.08, Age) * (1.0 - Smooth(0.4 * BackAt, BackAt, Age)), std::min(1.0, 0.25 + 0.5 * Age), Own * 7u + 400u + K);
		}
		for (int K = 0; K < 2; ++K)
		{
			Puff(Billow, Big * (0.1 + (0.35 + 0.15 * K) * Age), 0.3 * Big * (K == 0 ? -1.0 : 1.0), Big * (0.8 + 0.9 * K), Big * (0.65 + 0.42 * Age), 0.78, 0.83, 0.85, 0.26 * Smooth(0.35, 1.1, Age) * (1.0 - Smooth(1.8, SplashLasts, Age)), std::min(1.0, 0.45 + 0.2 * Age), Own * 7u + 420u + K);
		}
	}
	/** Whether something burns where this one struck. (About one in four, and the place's fires together never more than its caller draws.) */
	inline bool Burns(uint32_t Own) { return Dice(Own, 71u) < 0.26; }
	/** How strongly such a fire burns at an age in seconds, and how long it lasts: it takes hold, burns, and dies down slowly. */
	constexpr double FireLasts = 26.0;
	inline double FireAt(double Age) { return Smooth(0.25, 1.6, Age) * (1.0 - Smooth(12.0, FireLasts, Age)); }
}
