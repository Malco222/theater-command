#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "Campaign/MapArmies.h"

/**
 * (Release 2, tc.Map.TrueFight; Brian, 24 December 2026, of all the game's graphics: "Make this the new go forward standard
 * on all graphics"; and of the map: "i love the realistic view and i want this to look like a 3d movie production".) AN
 * ATTACK ON THE CAMPAIGN MAP, SEEN. Until now a battle sent in from the map was one puff of smoke, and its result stood on
 * the screen in the same breath. With the row on the army that was sent goes at the enemy before the player's eyes: the
 * guns fire, shells burst on the defenders' line, the tanks drive forward firing with the men beside them, some are hit
 * and burn; and after four seconds and a half it is decided. Won, the defenders fall back and the army marches on into the
 * ground it has taken; lost, it goes back the way it came through the smoke. What was hit burns on for half a minute.
 *
 * This file says who goes where and when, who fires at whom, where each shell falls and who is hit. Plain numbers without
 * Unreal, so that Tools/map_fight can fight a battle and look at every moment of it. CampaignFights.cpp lays it on the
 * ground and draws it.
 *
 * Seconds are counted from the first gun. Places are in metres of the models, as in MapArmies.h: an attacker's from the
 * middle of his own column (X the way it goes, Y to its right), a defender's from the foot of his flag (X toward the
 * attackers).
 */
namespace TheaterMapFight
{
	using TheaterMapArmies::EWhat;
	using TheaterMapArmies::FThing;
	using TheaterMapArmies::Throw;

	constexpr double Decides = 4.4; // the battle is decided
	constexpr double Hands = 4.6;   // and its result is told: won, those who attacked march on from where they are to their place on the new ground
	constexpr double Fled = 6.6;    // won: the last of the defenders is out of sight in the smoke
	constexpr double Home = 8.6;    // lost: they are back where they set out from
	constexpr double Barrage = 3.4; // where nobody is seen to go forward: so long the shells fall
	constexpr double WreckLasts = 29.0; // and so long after it was hit a wreck is gone from the field
	constexpr double Clear = 34.0;  // all of it is over
	constexpr int MostColumns = 3, MostFigures = 54, MostShells = 30;
	constexpr double MostWay = 108.0; // metres that are seen to be crossed
	constexpr double Closing = 34.0;  // the last of them, which are fought for: what lies before is crossed as an army on the map marches

	inline double Smooth(double A, double B, double X)
	{
		const double T = X <= A ? 0.0 : X >= B ? 1.0 : (X - A) / (B - A);
		return T * T * (3.0 - 2.0 * T);
	}

	/** What is known of a fight before it is seen. */
	struct FAsk
	{
		struct FColumnAsk
		{
			std::vector<FThing> Things; // the army that goes, as it stands round its flag
			double Reach = 7.0;         // how far from the flag they stand
			double Gap = 40.0;          // the way from its flag to the defenders' flag
			double Against = 7.0;       // how far toward it the defenders stand (all four in metres of this army's own)
			bool bWhole = true;         // all of that army goes (else those who go set out from in front of those who stay)
			bool bReturns = false;      // it goes back to where it stood, won or lost (an assault on the town it lies before)
		};
		std::vector<FColumnAsk> Columns;
		std::vector<FThing> Theirs;
		double TheirReach = 7.0;
		double Toward = 0.0;        // the way to the attackers, in degrees to the right of the way the defenders face
		bool bWon = true, bYielded = false;
		double Loss = 0.1, TheirLoss = 0.1; // the share of its men each side lost
		int Guns = 0, TheirGuns = 0;        // corps of artillery
		uint32_t Seed = 1;
	};

	struct FFigure
	{
		EWhat What = EWhat::Rifleman;
		int Column = -1; // or -1: one of the defenders
		double X = 0.0, Y = 0.0, Turn = 0.0, Size = 1.0; // where it stands in its army
		double Late = 0.0;    // how long after the first it sets off
		double HitAt = -1.0;  // when it is hit, or never
		uint32_t Own = 0;
		// ---- (over the sea) Which landing craft brings it, how far behind the bow and to the right of its middle it stands in
		// there, and when it leaves over the ramp.
		int Boat = -1;
		double Back = 0.0, Aside = 0.0, Off = 0.0;
	};
	/** (Over the sea.) A landing craft: men in the small ones, a tank in a big one. Along the way of the first column, as those it brings. */
	struct FBoat
	{
		double Y = 0.0;      // how far to the right of the way it comes in
		double Ground = 0.0; // how far along it its bow is when it touches
		double Far = 16.0;   // and how far short of that as it is first seen
		double Room = 40.0;  // how far it can back off again before there is land behind it
		double Late = 0.0;   // when it touches
		double Leaves = 7.0; // and when it backs off again
		double HitAt = -1.0;
		bool bBig = false;
		uint32_t Own = 0;
		double Long() const { return bBig ? 14.0 : 10.2; }
		double Beam() const { return bBig ? 4.8 : 3.5; }
	};
	/** (Over the sea.) The destroyer that lies off the beach and fires over the boats: her place counted as theirs is, in metres of the army's. */
	struct FEscort
	{
		bool bThere = false;
		double X = 0.0, Y = 0.0; // her middle as the boats are first seen
		double Heads = 90.0;     // the way her bows point, in degrees to the right of the way inland
		double Bears = 90.0;     // and her guns, in degrees to the right of her bows
		double Until = 1e9;      // when she is lost to sight, as the boats are
		std::vector<double> Fires; // when she fires: the turrets before her bridge and those behind it by turns
	};
	/** One gun fired: by whom, when, and where its shell strikes (in the frame of those it is fired at). */
	struct FShot
	{
		double At = 0.0;
		int By = 0;
		int On = -1; // the figure it is fired at, or none
		double X = 0.0, Y = 0.0;
	};
	/** A shell of the artillery, from beyond the field. Column: on which of the attackers it falls, or -1 on the defenders. */
	struct FShell
	{
		double At = 0.0;
		int Column = -1;
		double X = 0.0, Y = 0.0; // (an attacker's X from where his column's middle is as it falls)
		double Size = 1.0;
		bool bFire = false;
	};
	struct FColumn
	{
		double From = 0.0, To = 0.0; // how far along its way its middle is as it sets out, and where it comes closest
		double Side = 0.0;           // how far to the right of its way it goes at the end of it, to leave room for another
		bool bOnward = true;         // it goes on into the ground it has taken; else it goes back
	};
	struct FPlan
	{
		std::vector<FColumn> Columns;
		std::vector<FFigure> Figures; // (the attackers first)
		std::vector<FShot> Shots;     // in the order they are fired
		std::vector<FShell> Shells;
		int Attackers = 0;
		double Toward = 0.0;
		bool bWon = true, bYielded = false;
		uint32_t Seed = 1;
		// ---- (over the sea: PlanLanding, MapLanding.h) The boats, how much later than in another battle all of it is while they come in,
		// how far along the way the water ends, and when the result is told.
		std::vector<FBoat> Boats;
		double Lead = 0.0, Shore = 0.0, HandsAt = Hands;
		FEscort Escort;
		bool HasTroops() const { return Attackers > 0; }
	};

	inline bool IsVehicle(EWhat What) { return What == EWhat::Tank || What == EWhat::HeavyTank || What == EWhat::Carrier; }
	inline bool IsMan(EWhat What) { return What == EWhat::Rifleman || What == EWhat::Pioneer; }
	inline bool HasGun(EWhat What) { return What == EWhat::Tank || What == EWhat::HeavyTank || What == EWhat::Gun; }
	/** Whether it goes forward in an attack, and whether it leaves a place it has lost: a bunker, a crag and a bridge on its lorry do neither. */
	inline bool Goes(EWhat What) { return IsVehicle(What) || IsMan(What) || What == EWhat::Rider; }
	inline bool Leaves(EWhat What) { return Goes(What) || What == EWhat::Gun; }

	// ---- Over the sea.
	constexpr double LandLead = 2.2;     // the boats are seen to come in for so long, and all else is that much later than in another battle
	constexpr double LandTurns = LandLead + 4.2; // a landing that fails: those who are left turn round
	constexpr double LandBack = LandLead + 7.4;  // and are in their boats again
	constexpr int AtSea = -2;            // (a shell's Column) it falls among the boats: its place is counted along the way itself
	constexpr double RampLong = 2.0, FloorHigh = 0.35; // a landing craft's ramp, and its floor over the water
	constexpr double BoatGoes = 6.0;     // so many seconds after it backed off it is out of sight
	constexpr double BoatSinks = 5.0;    // and after it was hit
	/** The share of a run that is behind one who sets off at A and is there at B: fast at first, slower toward the end. */
	inline double Run(double A, double B, double T)
	{
		const double U = T <= A ? 0.0 : T >= B ? 1.0 : (T - A) / std::max(B - A, 1e-6);
		return 1.0 - std::pow(1.0 - U, 1.35);
	}
	/** A landing craft at one moment. */
	struct FBoatPose
	{
		double X = 0.0;     // how far along the way its bow is
		double Pace = 0.0;  // metres a second, less than nothing as it backs off
		double Drop = 0.0;  // its ramp: 0 up, 1 down
		double Under = 0.0; // how far it lies too deep, in metres
		double Tilt = 0.0;  // and how far its stern has gone down, in degrees
		bool bShown = true;
	};
	// A bank of mist on the water: what comes from the sea is there when it has gathered, and comes out of it as it thins; what goes
	// home is gone when it has gathered again. (Without it boats and a ship stood on empty water from one picture to the next.)
	constexpr double VeilGathers = 0.45, VeilLasts = 2.6;
	/** How thick such a bank is, so many seconds after it began to gather: 0 to 1. */
	inline double Veil(double Since) { return Smooth(0.0, VeilGathers, Since) * (1.0 - Smooth(VeilGathers + 0.10, VeilLasts, Since)); }

	inline FBoatPose BoatAt(const FPlan& Plan, int Which, double Time)
	{
		const FBoat& B = Plan.Boats[static_cast<size_t>(Which)];
		FBoatPose Now;
		const bool bHit = B.HitAt >= 0.0 && Time > B.HitAt;
		// (struck, it runs on a little, fills by the stern and is gone)
		const double Moves = bHit ? B.HitAt + 0.45 * (1.0 - std::exp(-(Time - B.HitAt) / 0.45)) : Time;
		auto In = [&](double T)
		{
			const double Share = std::min(std::max(T / std::max(B.Late, 1e-6), 0.0), 1.0);
			const double Gone = std::max(T - B.Leaves, 0.0), Off = 5.5 * Gone * Gone / (Gone + 1.3);
			return B.Ground - B.Far * std::pow(1.0 - Share, 1.6) - B.Room * (1.0 - std::exp(-Off / B.Room));
		};
		Now.X = In(Moves);
		Now.Pace = bHit ? 0.0 : (In(Moves + 0.05) - In(Moves - 0.05)) / 0.1;
		if (bHit)
		{
			Now.Under = 2.9 * Smooth(0.5, BoatSinks - 0.2, Time - B.HitAt);
			Now.Tilt = 15.0 * Smooth(0.3, 3.0, Time - B.HitAt);
			Now.bShown = Time < B.HitAt + BoatSinks;
			return Now;
		}
		Now.Drop = Smooth(B.Late - 0.08, B.Late + 0.34, Time) * (1.0 - Smooth(B.Leaves - 0.6, B.Leaves + 0.2, Time));
		Now.bShown = Time >= VeilGathers && Time < B.Leaves + BoatGoes; // (out of the mist, and into it again)
		return Now;
	}

	constexpr double EscortPace = 0.9; // metres a second along the coast
	/** The destroyer at one moment: her middle, and whether she is to be seen. */
	inline bool EscortAt(const FEscort& Of, double Time, double& OutX, double& OutY)
	{
		const double Way = EscortPace * Time, A = Of.Heads / 57.29578;
		OutX = Of.X + Way * std::cos(A);
		OutY = Of.Y + Way * std::sin(A);
		return Of.bThere && Time >= VeilGathers && Time < Of.Until;
	}

	/** How far along its way the middle of a column is. */
	inline double Advance(const FPlan& Plan, int Column, double Time)
	{
		const FColumn& C = Plan.Columns[static_cast<size_t>(Column)];
		if (!Plan.Boats.empty())
		{
			return C.From + (C.To - C.From) * (C.bOnward ? Run(Plan.Lead + 0.8, Plan.HandsAt, Time) : Run(Plan.Lead + 0.8, LandTurns, Time) * (1.0 - Smooth(LandTurns, LandBack, Time)));
		}
		const double Close = std::min(C.To - C.From, Closing), Before = C.To - C.From - Close;
		if (C.bOnward)
		{
			return C.From + Before * Smooth(0.1, 2.1, Time) + Close * Smooth(0.2, Hands, Time);
		}
		// (it is held a little short of the closest, and goes back when it has not got through)
		const double Out = Before * Smooth(0.1, 2.1, Time) + 0.86 * Close * Smooth(0.2, Decides - 0.5, Time);
		return C.From + Out * (1.0 - Smooth(Decides, Home - 0.2, Time));
	}
	/** How loosely those who go forward go: 0 as they stood, 1 in the midst of it. */
	inline double Loose(bool bOnward, double Time)
	{
		return Smooth(0.2, 1.6, Time) * (1.0 - Smooth(bOnward ? Decides - 0.9 : Home - 2.4, bOnward ? Hands : Home, Time));
	}

	/** A figure at one moment. */
	struct FPose
	{
		double X = 0.0, Y = 0.0; // an attacker's along his way and to its right, a defender's from his flag
		double Turn = 0.0;       // degrees to the right of the way he faces
		double Fallen = 0.0;     // a man: 0 on his feet, 1 on the ground
		double Pace = 0.0;       // metres a second, for the dust
		bool bShown = true, bHit = false;
		double Moves = 0.0;      // the time by which it moves: the battle's, and what is hit moves no more
		double Deck = 0.0;       // (over the sea) how far over the water he stands, in his boat or on its ramp; or in it, before the sand
		bool bAboard = false;    // and whether his boat carries him
	};

	/** (Over the sea.) One of those who land: in his boat, over the ramp, up the beach to his place, and back again where it has failed. */
	inline FPose PoseAshore(const FPlan& Plan, const FFigure& F, double Time)
	{
		const FColumn& C = Plan.Columns[static_cast<size_t>(F.Column)];
		const FBoat& B = Plan.Boats[static_cast<size_t>(F.Boat)];
		FPose Now;
		Now.bHit = F.HitAt >= 0.0 && Time >= F.HitAt;
		const bool bAboard = Now.bHit && F.HitAt < F.Off; // (he goes down with her)
		const double Runs = IsVehicle(F.What) ? 0.5 : 0.15;
		Now.Moves = Now.bHit && !bAboard ? F.HitAt + Runs * (1.0 - std::exp(-(Time - F.HitAt) / Runs)) : Time;
		const double Phase = 6.2832 * Throw(F.Own, 11u), Rate = 1.5 + 0.9 * Throw(F.Own, 12u);
		auto Aboard = [&](double T, double& OutX, double& OutY, double& OutHigh)
		{
			const FBoatPose At = BoatAt(Plan, F.Boat, T);
			OutX = At.X - F.Back;
			OutY = B.Y + F.Aside;
			OutHigh = FloorHigh - At.Under;
		};
		// (down the ramp, and to the waist in what water there is before the sand)
		auto Down = [&](double Before) { return FloorHigh * (1.0 - Smooth(-0.2, RampLong, Before)) - (IsVehicle(F.What) ? 0.45 : 0.62) * Smooth(RampLong - 0.3, RampLong + 1.1, Before); };
		auto Place = [&](double T, double& OutX, double& OutY, double& OutHigh)
		{
			if (T <= F.Off || bAboard)
			{
				Aboard(T, OutX, OutY, OutHigh);
				return;
			}
			double X0 = 0.0, Y0 = 0.0, High = 0.0;
			Aboard(F.Off, X0, Y0, High);
			const double Until = C.bOnward ? Plan.HandsAt : LandTurns;
			const double Gone = Run(F.Off, Until, T), Mid = Smooth(0.05, 0.35, Gone) * (C.bOnward ? 1.0 - Smooth(0.75, 1.0, Gone) : 1.0);
			OutX = X0 + (C.To + F.X - X0) * Gone + (IsMan(F.What) ? 0.45 * Mid * std::sin(Rate * 1.6 * T + Phase) : 0.0);
			OutY = Y0 + (F.Y * (1.0 + 0.25 * Mid) - Y0) * Smooth(0.22, 0.95, Gone) + 0.3 * Mid * std::sin(Rate * T + 2.0 * Phase);
			OutHigh = Down(OutX - B.Ground);
			if (!C.bOnward && T > LandTurns)
			{
				// (back over the sand and up the ramp he came down)
				const double Late = 0.6 * Throw(F.Own, 13u), Back = Smooth(LandTurns + Late, LandBack - 0.5 + Late, T);
				double X1 = 0.0, Y1 = 0.0, High1 = 0.0;
				Aboard(T, X1, Y1, High1);
				OutX += (X1 - OutX) * Back;
				OutY += (Y1 - OutY) * Smooth(0.0, 0.8, Back);
				OutHigh = std::min(High1, Down(OutX - BoatAt(Plan, F.Boat, T).X));
			}
		};
		Place(Now.Moves, Now.X, Now.Y, Now.Deck);
		double X0 = 0.0, Y0 = 0.0, X1 = 0.0, Y1 = 0.0, High = 0.0;
		Place(Now.Moves - 0.12, X0, Y0, High);
		Place(Now.Moves + 0.12, X1, Y1, High);
		const double VX = (X1 - X0) / 0.24, VY = (Y1 - Y0) / 0.24;
		const bool bCarried = bAboard || Now.Moves <= F.Off || (!C.bOnward && Now.Moves > LandBack + 0.1);
		Now.bAboard = bCarried;
		Now.Pace = Now.bHit || bCarried ? 0.0 : std::hypot(VX, VY);
		if (!bCarried)
		{
			const bool bBack = VX < -0.4;
			const double Heading = std::atan2(bBack ? -VY : VY, std::max(std::fabs(VX), 0.8)) * 57.29578, Going = Smooth(0.3, 2.0, std::hypot(VX, VY));
			Now.Turn = F.Turn * (C.bOnward ? Smooth(Plan.HandsAt - 0.8, Plan.HandsAt, Now.Moves) : 0.0) * (1.0 - Going) + std::min(std::max(Heading, -40.0), 40.0) * Going + (bBack && !IsVehicle(F.What) ? 180.0 * Smooth(0.4, 2.0, -VX) : 0.0);
		}
		if (Now.bHit && !IsVehicle(F.What))
		{
			Now.Fallen = Smooth(0.0, 0.32, Time - F.HitAt);
		}
		const bool bBoat = BoatAt(Plan, F.Boat, Time).bShown;
		Now.bShown = bAboard ? bBoat : Now.bHit ? Time < F.HitAt + WreckLasts : C.bOnward ? Time < Plan.HandsAt && (bBoat || !bCarried) : bBoat;
		return Now;
	}

	inline FPose Pose(const FPlan& Plan, int Which, double Time)
	{
		const FFigure& F = Plan.Figures[static_cast<size_t>(Which)];
		if (F.Boat >= 0)
		{
			return PoseAshore(Plan, F, Time);
		}
		FPose Now;
		Now.bHit = F.HitAt >= 0.0 && Time >= F.HitAt;
		// (what is hit stays where it was: a tank runs on for a little, a man goes down in his stride)
		const double Runs = IsVehicle(F.What) ? 0.5 : 0.15;
		const double Moves = Now.bHit ? F.HitAt + Runs * (1.0 - std::exp(-(Time - F.HitAt) / Runs)) : Time;
		Now.Moves = Moves;
		const double Phase = 6.2832 * Throw(F.Own, 11u), Rate = 1.5 + 0.9 * Throw(F.Own, 12u);
		if (F.Column >= 0)
		{
			const FColumn& C = Plan.Columns[static_cast<size_t>(F.Column)];
			auto Place = [&](double T, double& OutX, double& OutY)
			{
				const double Free = Loose(C.bOnward, T), Going = Advance(Plan, F.Column, T - F.Late * Smooth(0.0, 0.8, T) * (1.0 - Smooth(C.bOnward ? Decides - 0.8 : Home - 1.5, C.bOnward ? Hands : Home - 0.4, T)));
				// (the men in short rushes, one after another; the vehicles swing a little to either hand)
				const double Rush = IsMan(F.What) ? 0.75 * std::sin(Rate * 1.6 * T + Phase) : 0.0;
				const double Swing = IsVehicle(F.What) ? 0.9 * std::sin(0.8 * Rate * T + Phase) : 0.35 * std::sin(Rate * T + 2.0 * Phase);
				const double Along = C.To > C.From ? Smooth(0.35 * (C.To - C.From), C.To - C.From, Going - C.From) : 0.0;
				OutX = Going + F.X + Free * Rush;
				OutY = F.Y * (1.0 + 0.28 * Free) + Free * Swing + C.Side * Along;
			};
			Place(Moves, Now.X, Now.Y);
			double X0 = 0.0, Y0 = 0.0, X1 = 0.0, Y1 = 0.0;
			Place(Moves - 0.12, X0, Y0);
			Place(Moves + 0.12, X1, Y1);
			const double VX = (X1 - X0) / 0.24, VY = (Y1 - Y0) / 0.24;
			Now.Pace = Now.bHit ? 0.0 : std::hypot(VX, VY);
			// (it points the way it goes; a tank that goes back keeps its front to the enemy, a man turns round)
			const bool bBack = VX < -0.4;
			const double Heading = std::atan2(bBack ? -VY : VY, std::max(std::fabs(VX), 0.8)) * 57.29578;
			const double Going = Smooth(0.3, 2.0, std::hypot(VX, VY));
			Now.Turn = F.Turn * (1.0 - Going) + std::min(std::max(Heading, -40.0), 40.0) * Going + (bBack && !IsVehicle(F.What) ? 180.0 * Smooth(0.4, 2.0, -VX) : 0.0);
			Now.bShown = Now.bHit || Time < (C.bOnward ? Hands : Home);
		}
		else
		{
			// The defenders hold where they stand, their front to those who come, and when they have lost they go.
			const double Bears = Smooth(0.0, 1.1, Time - 0.5 * F.Late) * (Plan.bWon ? 1.0 : 1.0 - Smooth(Plan.Lead + Home - 1.6, Plan.Lead + Home, Time));
			const double A = Plan.Toward / 57.29578;
			Now.X = F.X;
			Now.Y = F.Y;
			Now.Turn = F.Turn * (1.0 - 0.6 * Bears) + (Leaves(F.What) ? Plan.Toward * Bears : 0.0);
			if (Plan.bWon && Leaves(F.What))
			{
				const double Off = Plan.bYielded ? 0.7 + 0.7 * F.Late : Plan.Lead + Decides - 1.0 + F.Late, Pace = IsVehicle(F.What) ? 5.6 : 4.8;
				const double Gone = std::max(Moves - Off, 0.0), Far = Pace * Gone * Gone / (Gone + 0.8);
				const double Spread = 0.16 * Far * (F.Y * std::cos(A) - F.X * std::sin(A) >= 0.0 ? 1.0 : -1.0);
				Now.X += -Far * std::cos(A) - Spread * std::sin(A);
				Now.Y += -Far * std::sin(A) + Spread * std::cos(A);
				Now.Pace = Gone > 0.0 && !Now.bHit ? Pace * Smooth(0.0, 0.8, Gone) : 0.0;
				// (the men turn and run, a gun is dragged off, and a tank backs away with its front to them)
				Now.Turn += (IsVehicle(F.What) ? 0.0 : 180.0) * Smooth(0.0, 0.35, Gone);
			}
			Now.bShown = Now.bHit || Time < Plan.Lead + (Plan.bWon ? Fled : Home);
		}
		if (Now.bHit && !IsVehicle(F.What) && F.What != EWhat::Gun)
		{
			Now.Fallen = Smooth(0.0, 0.32, Time - F.HitAt);
		}
		if (Now.bHit && Time > F.HitAt + WreckLasts)
		{
			Now.bShown = false;
		}
		return Now;
	}

	/** The fight set out: who goes, who is hit, who fires and where the shells fall. */
	inline FPlan Plan(const FAsk& Ask)
	{
		FPlan Out;
		Out.bWon = Ask.bWon;
		Out.bYielded = Ask.bWon && Ask.bYielded;
		Out.Toward = Ask.Toward;
		Out.Seed = Ask.Seed;
		uint32_t Drawn = 100u;
		auto Luck = [&]() { return Throw(Ask.Seed, ++Drawn); };
		auto Bell = [&]() { return (Luck() + Luck() + Luck() - 1.5) / 1.5; }; // (-1 to 1, mostly near the middle)

		const int Columns = std::min(static_cast<int>(Ask.Columns.size()), MostColumns);
		const int Room = MostFigures - std::min(static_cast<int>(Ask.Theirs.size()), MostFigures * 2 / 5);
		for (int C = 0; C < Columns; ++C)
		{
			const FAsk::FColumnAsk& Army = Ask.Columns[static_cast<size_t>(C)];
			FColumn Way;
			// (closest: some six metres between the foremost of the one and the foremost of the other)
			Way.To = std::max(Army.Gap - Army.Against - Army.Reach - 6.0, 0.0);
			// (those who go out of an army that stays set out from in front of it)
			Way.From = Army.bWhole ? 0.0 : std::min(Army.Reach + 3.0, Way.To);
			Way.bOnward = Ask.bWon && !Army.bReturns;
			// (over a very long way they are seen from where they break cover)
			Way.From = std::max(Way.From, Way.To - MostWay);
			Way.Side = C == 0 ? 0.0 : C == 1 ? 7.0 : -7.0;
			Out.Columns.push_back(Way);
			// (the first column shows every one of its own, the others what there is room for: the vehicles first)
			const int Most = C == 0 ? Room : (Room - static_cast<int>(Out.Figures.size())) / std::max(Columns - C, 1);
			int Taken = 0;
			for (int Pass = 0; Pass < 2; ++Pass)
			{
				for (const FThing& One : Army.Things)
				{
					if (IsVehicle(One.What) != (Pass == 0) || !Goes(One.What) || Taken >= Most)
					{
						continue;
					}
					++Taken;
					FFigure F;
					F.What = One.What;
					F.Column = C;
					F.X = One.X;
					F.Y = One.Y;
					F.Turn = One.Turn;
					F.Size = One.Size;
					F.Own = Ask.Seed * 977u + static_cast<uint32_t>(Out.Figures.size()) * 131u + 7u;
					F.Late = (IsVehicle(One.What) ? 0.10 : 0.28) + 0.30 * Throw(F.Own, 3u) + 0.02 * std::max(Army.Reach - One.X, 0.0);
					Out.Figures.push_back(F);
				}
			}
		}
		Out.Attackers = static_cast<int>(Out.Figures.size());
		for (const FThing& One : Ask.Theirs)
		{
			if (static_cast<int>(Out.Figures.size()) >= MostFigures)
			{
				break;
			}
			FFigure F;
			F.What = One.What;
			F.X = One.X;
			F.Y = One.Y;
			F.Turn = One.Turn;
			F.Size = One.Size;
			F.Own = Ask.Seed * 977u + static_cast<uint32_t>(Out.Figures.size()) * 131u + 7u;
			F.Late = 0.7 * Throw(F.Own, 3u);
			Out.Figures.push_back(F);
		}

		// Who is hit. The tanks one after another through the fight; the men as the fire finds them.
		auto Hit = [&](bool bOurs, bool bVehicles, double Share, int Least)
		{
			std::vector<int> Of;
			for (int K = bOurs ? 0 : Out.Attackers; K < (bOurs ? Out.Attackers : static_cast<int>(Out.Figures.size())); ++K)
			{
				const EWhat What = Out.Figures[static_cast<size_t>(K)].What;
				if (bVehicles ? IsVehicle(What) || What == EWhat::Gun : IsMan(What) || What == EWhat::Rider)
				{
					Of.push_back(K);
				}
			}
			const int All = static_cast<int>(Of.size());
			// (never all of them: some come through every battle)
			const int Many = std::min(std::max(static_cast<int>(std::lround(All * Share)), std::min(Least, All)), All > 1 ? All - 1 : All * (Least > 0 ? 1 : 0));
			for (int K = 0; K < Many; ++K)
			{
				const int At = K + static_cast<int>(Luck() * (All - K)) % std::max(All - K, 1);
				std::swap(Of[static_cast<size_t>(K)], Of[static_cast<size_t>(At)]);
				const double From = bOurs ? 1.7 : 1.0, To = bOurs ? (Ask.bWon ? 3.7 : Decides + 0.7) : 3.9;
				Out.Figures[static_cast<size_t>(Of[static_cast<size_t>(K)])].HitAt = From + (To - From) * (K + 0.15 + 0.7 * Luck()) / Many;
			}
		};
		const double Loss = std::min(std::max(Ask.Loss, 0.0), 1.0), TheirLoss = std::min(std::max(Ask.TheirLoss, 0.0), 1.0);
		if (!Out.bYielded)
		{
			Hit(true, true, Ask.bWon ? 1.4 * Loss : 0.25 + 1.2 * Loss, Ask.bWon ? 0 : 1);
			Hit(true, false, Ask.bWon ? 0.08 + 1.2 * Loss : 0.28 + 1.2 * Loss, Ask.bWon ? 1 : 2);
			Hit(false, true, Ask.bWon ? 0.35 + 0.8 * TheirLoss : 1.2 * TheirLoss, Ask.bWon ? 1 : 0);
			Hit(false, false, Ask.bWon ? 0.35 + 0.8 * TheirLoss : 0.06 + TheirLoss, Ask.bWon ? 2 : 0);
		}

		// The artillery. Most of it before they reach the line; the defenders' guns on those who come.
		if (!Out.bYielded || Out.Attackers == 0)
		{
			const bool bAlone = Out.Attackers == 0;
			const int Ours = std::min((bAlone ? 9 : 7) + 3 * Ask.Guns, 16);
			for (int K = 0; K < Ours; ++K)
			{
				FShell S;
				S.At = 0.10 + (bAlone ? Barrage : 2.7) * (K + 0.9 * Luck()) / Ours;
				S.X = 1.5 + 7.5 * Bell();
				S.Y = (Ask.TheirReach + 3.0) * Bell();
				S.Size = 0.85 + 0.45 * Luck();
				S.bFire = K % 5 == 2;
				Out.Shells.push_back(S);
			}
			const int Back = bAlone ? 0 : std::min(3 + 2 * Ask.TheirGuns + (Ask.bWon ? 0 : 3), MostShells - Ours);
			for (int K = 0; K < Back; ++K)
			{
				FShell S;
				S.At = 0.9 + 3.3 * (K + 0.9 * Luck()) / Back;
				S.Column = static_cast<int>(Luck() * Columns) % std::max(Columns, 1);
				// (beside them and between them: one that kills has a figure of its own)
				S.X = 2.0 + 7.0 * Bell();
				S.Y = (Luck() < 0.5 ? -1.0 : 1.0) * (1.5 + 8.0 * Luck());
				S.Size = 0.7 + 0.4 * Luck();
				Out.Shells.push_back(S);
			}
			std::stable_sort(Out.Shells.begin(), Out.Shells.end(), [](const FShell& A, const FShell& B) { return A.At < B.At; });
		}

		// The tanks and the guns on the field. Each fires as it can load, at one of the others; the shot that kills one is fired just before.
		if (!Out.bYielded && Out.Attackers > 0)
		{
			for (int K = 0; K < static_cast<int>(Out.Figures.size()); ++K)
			{
				const FFigure& F = Out.Figures[static_cast<size_t>(K)];
				const bool bOurs = K < Out.Attackers;
				if (!HasGun(F.What))
				{
					continue;
				}
				const int First = bOurs ? Out.Attackers : 0, Many = bOurs ? static_cast<int>(Out.Figures.size()) - Out.Attackers : Out.Attackers;
				const double Until = std::min(F.HitAt >= 0.0 ? F.HitAt : 99.0, bOurs ? (Ask.bWon ? Decides : Decides + 1.6) : (Ask.bWon ? Decides - 0.9 : Decides + 2.2));
				for (double T = 0.7 + 1.0 * Throw(F.Own, 21u); T < Until; T += 1.15 + 0.7 * Luck())
				{
					FShot S;
					S.At = T;
					S.By = K;
					S.X = 5.0 * Bell();
					S.Y = 7.0 * Bell();
					if (Many > 0)
					{
						S.On = First + static_cast<int>(Luck() * Many) % Many;
						if (Out.Figures[static_cast<size_t>(S.On)].HitAt >= 0.0 && Out.Figures[static_cast<size_t>(S.On)].HitAt < T)
						{
							S.On = -1;
						}
					}
					Out.Shots.push_back(S);
				}
			}
			std::stable_sort(Out.Shots.begin(), Out.Shots.end(), [](const FShot& A, const FShot& B) { return A.At < B.At; });
		}
		return Out;
	}

	/**
	 * The machine guns and rifles: one tracer round for each beat of a clock, from someone who can still fire to someone
	 * on the other side. (Brian, 18 November 2026: one round in five is a tracer, and it is yellow. The others are not seen.)
	 */
	constexpr double Beat = 0.105, RoundFlies = 0.26;
	struct FRound
	{
		int By = -1, On = -1;
		double Fired = 0.0;
		double WideX = 0.0, WideY = 0.0; // how far it goes wide of him, in metres
	};
	inline bool RoundAt(const FPlan& Plan, long long Which, FRound& Out)
	{
		const double Fired = Which * Beat;
		const int All = static_cast<int>(Plan.Figures.size());
		if (Plan.Attackers == 0 || Plan.Attackers == All || Plan.bYielded || Fired < 0.6 || Fired > Plan.Lead + (Plan.bWon ? Decides + 0.1 : Home - 2.0))
		{
			return false;
		}
		const uint32_t Own = Plan.Seed * 4057u + static_cast<uint32_t>(Which) * 97u;
		const bool bOver = Fired > Plan.Lead + Decides, bAtSea = Fired < 1.5 * Plan.Lead; // (nobody fires over the ramp of his boat)
		// (bursts from either side in turn, thinner once it is decided)
		const bool bOurs = Throw(Plan.Seed + static_cast<uint32_t>(Which / 4), 61u) < (bAtSea ? 0.0 : bOver ? 0.2 : 0.55);
		if (Throw(Own, 1u) > (bOver ? 0.45 : 0.86))
		{
			return false;
		}
		const int From = bOurs ? 0 : Plan.Attackers, Many = bOurs ? Plan.Attackers : All - Plan.Attackers, Against = bOurs ? Plan.Attackers : 0, Others = All - Many;
		for (uint32_t Try = 0; Try < 4u; ++Try)
		{
			// (one man fires a burst of four)
			const int By = From + static_cast<int>(Throw(Plan.Seed + static_cast<uint32_t>(Which / 4) * 31u, 70u + Try) * Many) % Many;
			const FFigure& F = Plan.Figures[static_cast<size_t>(By)];
			if (F.What == EWhat::Gun || F.What == EWhat::Pontoon || F.What == EWhat::Decking || F.What == EWhat::Crag || (F.HitAt >= 0.0 && F.HitAt <= Fired))
			{
				continue;
			}
			Out.By = By;
			Out.On = Against + static_cast<int>(Throw(Plan.Seed + static_cast<uint32_t>(Which / 4) * 31u, 80u + Try) * Others) % Others;
			Out.Fired = Fired;
			Out.WideX = 3.0 * (Throw(Own, 2u) - 0.5);
			Out.WideY = 3.4 * (Throw(Own, 3u) - 0.5);
			return true;
		}
		return false;
	}

	/**
	 * The way a column goes, from its flag to the other's: straight where it can, else in a bow to one side, round a town
	 * and clear of the water. Cost says how bad a place is to go through (0 open ground). Points of the way in Out, both
	 * ends with them; the worst of it is returned, the mean of its cost.
	 */
	template <class TCost>
	double Way(const std::array<double, 2>& A, const std::array<double, 2>& B, double HalfWide, TCost&& Cost, std::vector<std::array<double, 2>>& Out)
	{
		constexpr int Steps = 28;
		const double DX = B[0] - A[0], DY = B[1] - A[1];
		double Best = 1e18;
		for (const double Bow : { 0.0, 0.22, -0.22, 0.44, -0.44, 0.70, -0.70, 1.0, -1.0 })
		{
			const double CX = 0.5 * (A[0] + B[0]) - DY * Bow, CY = 0.5 * (A[1] + B[1]) + DX * Bow;
			double Sum = 0.0;
			std::vector<std::array<double, 2>> Now;
			for (int K = 0; K <= Steps; ++K)
			{
				const double T = static_cast<double>(K) / Steps, S = 1.0 - T;
				const double X = S * S * A[0] + 2.0 * S * T * CX + T * T * B[0], Y = S * S * A[1] + 2.0 * S * T * CY + T * T * B[1];
				const double VX = S * (CX - A[0]) + T * (B[0] - CX), VY = S * (CY - A[1]) + T * (B[1] - CY), V = std::max(std::hypot(VX, VY), 1e-9);
				Now.push_back({ X, Y });
				Sum += 0.5 * Cost(X, Y) + 0.25 * Cost(X - VY / V * HalfWide, Y + VX / V * HalfWide) + 0.25 * Cost(X + VY / V * HalfWide, Y - VX / V * HalfWide);
			}
			const double Mean = Sum / (Steps + 1), Weighed = Mean + 0.10 * std::fabs(Bow);
			if (Weighed < Best - 1e-9)
			{
				Best = Weighed;
				Out = Now;
			}
			if (Bow == 0.0 && Mean < 0.015)
			{
				break; // (nothing in the way)
			}
		}
		return Best;
	}
}
