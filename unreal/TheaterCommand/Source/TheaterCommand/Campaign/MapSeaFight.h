#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "Campaign/MapFight.h"

/**
 * (Release 2, tc.Map.TrueFightSea; Brian, 23 December 2026: "i want this to look like a 3d movie production".) A BATTLE AT SEA,
 * SEEN. Two fleets steam the same way in two lines, their guns trained across the water: half salvos by turns, columns of water
 * about the ships they are laid on, hits and fires; and whoever went down in it is seen to be struck, to heel over and to sink.
 *
 * The rules have fought it before any of this is drawn, so who is lost is told here and never decided. Plain numbers, for the game
 * (CampaignSeaFights.cpp) and for Tools/map_fight alike.
 *
 * Metres of the ships' own: X the way both lines steer, Y from the player's line toward the enemy's, nought between the two.
 * Side 0 is the player's (and his allies'), 1 the enemy's. Angles are degrees, from the bows toward +Y.
 */
namespace TheaterMapSeaFight
{
	using TheaterMapArmies::Throw;
	using TheaterMapFight::Smooth;

	enum EClass { Battleship = 0, Carrier = 1, Cruiser = 2, Destroyer = 3 };
	constexpr int Classes = 4;

	struct FClass
	{
		double Every;   // seconds between her half salvos
		int Columns;    // what falls beside the ship she fires at, in one of them
		double Column;  // and how large each is (the shape in MapRaid.h is about three and a half times as high)
		double Long, Beam, High; // of an ordinary one, where the game does not say; High: from the water to her mastheads
		double Sinks;   // seconds from her last blow until the sea closes over her
	};
	inline const FClass& Of(int Class)
	{
		static const FClass All[Classes] = { { 2.10, 3, 19.0, 220.0, 31.0, 38.0, 8.6 }, { 9.0, 0, 0.0, 220.0, 28.0, 34.0, 8.4 }, { 1.60, 2, 13.0, 180.0, 19.0, 30.0, 7.4 }, { 1.15, 1, 8.0, 108.0, 11.0, 22.0, 5.8 } };
		return All[std::clamp(Class, 0, Classes - 1)];
	}

	constexpr double Opens = 0.95;    // the first salvo: until then the turrets come round
	constexpr double Flies = 0.85;    // so long a shell is on its way
	constexpr double FirstBlow = 3.0, LastBlow = 4.7; // between these whoever is lost gets the blow that sinks her
	constexpr double Decided = 5.0;   // and then it can be told
	constexpr double Ceases = 8.6;    // the last salvo
	// Smoke is laid over the fleets' resting places and over both lines: at its thickest the ones are gone and the others are there,
	// and so they go home. (Without it nine ships stood somewhere else from one picture to the next.)
	constexpr double Gathers = 0.45, Thins = 2.1; // seconds until it is thickest, and until the last of it is gone
	/** How thick such a bank is, so many seconds after it began to gather: 0 to 1. */
	inline double Hides(double Since) { return Smooth(0.0, Gathers, Since) * (1.0 - Smooth(Gathers + 0.08, Thins, Since)); }
	constexpr double Glides = 0.75;   // so long a flag takes from its fleet to its line, and back
	constexpr double Speed = 14.0;    // metres a second: twenty-seven knots
	constexpr double SwingsBy = 62.0; // degrees a second at most, as the guns go over to another ship: three or four times as fast as they did, as all this is
	constexpr int LostMost = 3, EachMost = 5; // of one side
	constexpr double LineMost = 1000.0;       // metres: a line is not made longer than this for the sake of those that came through it
	constexpr double BearsLeast = 32.0, BearsMost = 148.0; // nobody fires at what lies nearer her own bows or stern than that: half her turrets would not bear

	/** What one side had there, and what of that it lost: by class. */
	struct FForce
	{
		std::array<int, Classes> Has{}, Lost{};
		int All() const { return Has[0] + Has[1] + Has[2] + Has[3]; }
	};
	struct FHull { int Side = 0, Class = Destroyer; bool bLost = false; double Long = 0.0, Beam = 0.0; };

	/**
	 * Which of a side's ships are shown, in the order of their line: those that were lost first of all, the largest first, then the
	 * largest of the rest; destroyers at its head and its tail. A carrier keeps out of a gun battle, so one is there only if she was
	 * lost in it, or if there is nothing else to show.
	 */
	inline std::vector<FHull> Pick(const FForce& Force, int Side, int Most)
	{
		std::vector<FHull> Out;
		std::array<int, Classes> Left = Force.Has;
		auto Take = [&](int Class, bool bLost)
		{
			FHull One;
			One.Side = Side;
			One.Class = Class;
			One.bLost = bLost;
			Out.push_back(One);
			--Left[static_cast<size_t>(Class)];
		};
		const int LostOf = std::min(LostMost, Most);
		auto Long = [&Out](int With)
		{
			double Sum = Of(With).Long;
			for (const FHull& One : Out) { Sum += Of(One.Class).Long + 60.0; }
			return Sum;
		};
		for (int Class = 0; Class < Classes; ++Class)
		{
			for (int K = 0; K < Force.Lost[static_cast<size_t>(Class)] && static_cast<int>(Out.size()) < LostOf; ++K) { Take(Class, true); }
		}
		// (what was lost but not shown was there all the same: it is not to be seen afloat)
		for (int Class = 0; Class < Classes; ++Class)
		{
			const int Shown = static_cast<int>(std::count_if(Out.begin(), Out.end(), [Class](const FHull& One) { return One.Class == Class; }));
			Left[static_cast<size_t>(Class)] = std::max(0, Left[static_cast<size_t>(Class)] - std::max(0, Force.Lost[static_cast<size_t>(Class)] - Shown));
		}
		// (a place is kept for a destroyer or two where there are any: a fleet is a mixed thing)
		const int Screen = Left[Destroyer] > 0 && Most >= 4 ? std::min(Left[Destroyer], Most >= 5 ? 2 : 1) : 0;
		for (const int Class : { Battleship, Cruiser })
		{
			while (Left[static_cast<size_t>(Class)] > 0 && static_cast<int>(Out.size()) < Most - Screen && (Out.empty() || Long(Class) + 170.0 * Screen < LineMost)) { Take(Class, false); }
		}
		while (Left[Destroyer] > 0 && static_cast<int>(Out.size()) < Most && (Out.empty() || Long(Destroyer) < LineMost)) { Take(Destroyer, false); }
		if (Out.empty() && Left[Carrier] > 0) { Take(Carrier, false); }
		// The line: the large ones in the middle, the small ones by turns ahead of them and astern.
		std::stable_sort(Out.begin(), Out.end(), [](const FHull& A, const FHull& B) { return A.Class < B.Class; });
		std::vector<FHull> Line;
		bool bAhead = Side == 0;
		for (const FHull& One : Out)
		{
			if (One.Class != Destroyer) { Line.push_back(One); continue; }
			Line.insert(bAhead ? Line.begin() : Line.end(), One);
			bAhead = !bAhead;
		}
		return Line;
	}

	struct FAim { double From = -9.0; int Target = -1; };
	struct FShip
	{
		int Side = 0, Class = Destroyer;
		bool bLost = false, bBlows = false, bStill = false; // (bStill: she lies at anchor)
		double Long = 100.0, Beam = 10.0, X = 0.0, Y = 0.0; // where she is as it begins
		double LostAt = 1e9, UnderAt = 1e9; // her last blow, and when the sea has closed over her
		double Lists = 0.0, Trims = 0.0;    // how far she heels over then, and how far she goes down by the head (or the stern)
		uint32_t Own = 1;
		std::vector<FAim> Aims;             // whom her guns are laid on, from when
		bool HasGuns() const { return Class != Carrier; }
	};
	struct FSalvo
	{
		int Ship = 0, Target = 0, Half = 0, Hit = -1; // (Half: which of her turrets fire; Hit: what it does, or none)
		double At = 0.0;
		int Columns = 0;
		std::array<double, 3> X{}, Y{};    // where its columns rise
		double Lands() const { return At + Flies; }
	};
	struct FHit
	{
		int Ship = 0;
		double At = 0.0, Along = 0.0;      // (Along: where on her, of half her length, from her middle toward her bows)
		bool bMortal = false;
	};
	struct FPlan
	{
		std::vector<FShip> Ships;
		std::vector<FSalvo> Salvos;        // by time
		std::vector<FHit> Hits;            // by time
		uint32_t Seed = 1;
		double HomeAt = 11.0;              // the fleets' own pieces are back
		double Until = 12.0;               // and the last of it has gone from the picture
		double Apart = 480.0;              // the two lines
		double Low = 0.0, High = 0.0;      // the water it takes, along X
		double Wide() const { return Apart + 2.0 * Beside; }
		static constexpr double Beside = 34.0; // and so much beyond each line
	};

	struct FPose
	{
		double X = 0.0, Y = 0.0, Turn = 0.0; // (Turn: how far off the line's course she steers)
		double Pace = 0.0, Ran = 0.0;
		double List = 0.0, Trim = 0.0, Under = 0.0;
		bool bGone = false;
	};

	/** Where a ship is, and how she lies. */
	inline FPose ShipAt(const FPlan& Plan, int Which, double Time)
	{
		const FShip& She = Plan.Ships[static_cast<size_t>(Which)];
		FPose Now;
		const double Phase = 6.2832 * Throw(She.Own, 3u), Slows = 2.3, Goes = She.bStill ? 0.0 : Speed;
		const double Whole = std::min(Time, She.LostAt), After = std::max(Time - She.LostAt, 0.0);
		Now.Pace = Goes * std::exp(-After / Slows);
		Now.Ran = Goes * (Whole + Slows * (1.0 - std::exp(-After / Slows)));
		Now.X = She.X + Now.Ran;
		Now.Y = She.Y;
		if (!She.bStill)
		{
			// (nobody steers a straight line under fire: the small ones least of all)
			const double Sways = She.Class == Destroyer ? 5.0 : 1.6, Rate = She.Class == Destroyer ? 0.62 : 0.42;
			Now.Y += Sways * std::sin(Rate * Time + Phase);
			Now.Turn = 57.29578 * std::atan2(Sways * Rate * std::cos(Rate * Time + Phase), Speed) * Now.Pace / Speed;
			// (and one that is sinking falls out of the line, away from the enemy)
			const double Away = She.Side == 0 ? -1.0 : 1.0, Falls = Smooth(0.0, 3.0, After);
			Now.Turn += 14.0 * Away * Falls;
			Now.Y += 0.16 * Away * Goes * Slows * Falls * (1.0 - std::exp(-After / Slows));
		}
		if (She.bLost && After > 0.0)
		{
			const double Share = After / std::max(She.UnderAt - She.LostAt, 0.1);
			Now.List = She.Lists * Smooth(0.03, 0.85, Share);
			Now.Trim = She.Trims * Smooth(0.25, 1.0, Share);
			Now.Under = (Of(She.Class).High + 0.5 * She.Long * std::sin(std::fabs(She.Trims) / 57.29578)) * std::pow(Smooth(0.30, 1.04, Share), 1.6) * 1.12; // (she settles slowly, and goes at the last)
			Now.bGone = Share >= 1.0;
		}
		Now.bGone = Now.bGone || Time < Gathers || Time >= Plan.HomeAt; // (out of the smoke, and into it again)
		return Now;
	}

	/** The way from one ship to another, from the first one's bows. */
	inline double BearingOf(const FPlan& Plan, int From, int To, double Time)
	{
		const FPose A = ShipAt(Plan, From, Time), B = ShipAt(Plan, To, Time);
		double Out = std::atan2(B.Y - A.Y, B.X - A.X) * 57.29578 - A.Turn;
		return Out - 360.0 * std::round(Out / 360.0);
	}
	/** How long her guns take from one ship to the next. */
	inline double SwingTime(double By) { return 0.25 + std::fabs(By) / (0.62 * SwingsBy); }

	/** The way her guns point: on the last of the ships they were laid on until then, or on their way to her from the one before. */
	inline double GunsAt(const FPlan& Plan, int Which, double Time)
	{
		const FShip& She = Plan.Ships[static_cast<size_t>(Which)];
		if (She.Aims.empty()) { return 0.0; }
		const double Held = std::min(Time, She.LostAt + 0.4); // (nobody lays them any more)
		auto On = [&](size_t K, double At) { return std::clamp(BearingOf(Plan, Which, She.Aims[K].Target, At), -BearsMost, BearsMost); };
		// (they come round from nearer fore and aft as it begins; one that is lost by then had them on somebody)
		const double First = On(0, std::min(Held, Opens)), Rest = (First > 0.0 ? 1.0 : -1.0) * (52.0 + 16.0 * Throw(She.Own, 5u));
		auto Coming = [&](double At) { return Rest + (On(0, At) - Rest) * Smooth(-0.75 + 0.2 * Throw(She.Own, 6u), Opens - 0.10, At); };
		size_t K = 0;
		double Was = 0.0;
		while (K + 1 < She.Aims.size() && She.Aims[K + 1].From <= Held)
		{
			const double At = She.Aims[K + 1].From, There = On(K, At);
			Was = K == 0 ? Coming(At) : Was + (There - Was) * Smooth(0.0, SwingTime(There - Was), At - She.Aims[K].From);
			++K;
		}
		if (K == 0) { return Coming(Held); }
		const double Now = On(K, Held);
		return Was + (Now - Was) * Smooth(0.0, SwingTime(Now - Was), Held - She.Aims[K].From);
	}

	/** Whether a place in the water lies on a ship, or within so much of her side, then or in the second after it. */
	inline bool LiesOnAny(const FPlan& Plan, double X, double Y, double Clear, double Time)
	{
		for (size_t K = 0; K < Plan.Ships.size(); ++K)
		{
			for (const double Later : { 0.0, 0.4, 0.8 })
			{
				const FPose Pose = ShipAt(Plan, static_cast<int>(K), Time + Later);
				const double A = Pose.Turn / 57.29578, Dx = X - Pose.X, Dy = Y - Pose.Y;
				if (!Pose.bGone && std::fabs(std::cos(A) * Dx + std::sin(A) * Dy) <= 0.5 * Plan.Ships[K].Long && std::fabs(-std::sin(A) * Dx + std::cos(A) * Dy) <= 0.5 * Plan.Ships[K].Beam + Clear) { return true; }
			}
		}
		return false;
	}

	/** The two lines laid out: how far apart, and each ship's place in hers. Hulls: both sides', each in the order of its line, from its head. */
	inline void LayLines(const std::vector<FHull>& Hulls, uint32_t Seed, bool bTheyLie, FPlan& Plan)
	{
		Plan = FPlan();
		Plan.Seed = Seed;
		int Largest[2] = { Destroyer, Destroyer };
		for (const FHull& One : Hulls)
		{
			if (One.Class != Carrier) { Largest[One.Side] = std::min(Largest[One.Side], One.Class); }
			FShip She;
			She.Side = One.Side;
			She.Class = One.Class;
			She.bLost = One.bLost;
			She.bStill = bTheyLie && One.Side == 1;
			She.Long = One.Long > 0.0 ? One.Long : Of(One.Class).Long;
			She.Beam = One.Beam > 0.0 ? One.Beam : Of(One.Class).Beam;
			She.Own = Seed * 31u + static_cast<uint32_t>(Plan.Ships.size()) * 7u + 11u;
			Plan.Ships.push_back(She);
		}
		const int Big = std::min(Largest[0], Largest[1]);
		Plan.Apart = Big == Battleship ? 500.0 : Big == Cruiser ? 430.0 : 330.0;
		Plan.Low = 1e9;
		Plan.High = -1e9;
		for (int Side = 0; Side < 2; ++Side)
		{
			// (from the head of the line astern; behind one that will be lost there is room to go by her)
			std::vector<FShip*> Line;
			for (FShip& She : Plan.Ships) { if (She.Side == Side) { Line.push_back(&She); } }
			double X = 0.0, Tail = 0.0;
			for (size_t K = 0; K < Line.size(); ++K)
			{
				if (K > 0) { X -= 0.5 * (Line[K - 1]->Long + Line[K]->Long) + 52.0 + 16.0 * Throw(Line[K]->Own, 1u) + (Line[K - 1]->bLost && !Line[K]->bStill ? 55.0 : 0.0); }
				Line[K]->X = X;
				Tail = X - 0.5 * Line[K]->Long;
			}
			const double Head = Line.empty() ? 0.0 : 0.5 * Line.front()->Long, Mid = 0.5 * (Head + Tail);
			for (FShip* She : Line)
			{
				// (the lines are level with each other halfway through it)
				She->X += -Mid - (She->bStill ? 0.0 : 0.5 * Ceases * Speed) + (Side == 0 ? -18.0 : 18.0) * (Throw(Seed, 2u) - 0.3);
				She->Y = (Side == 0 ? -0.5 : 0.5) * Plan.Apart + 9.0 * (Throw(She->Own, 2u) - 0.5);
				Plan.Low = std::min(Plan.Low, She->X - 0.5 * She->Long - 12.0);
				Plan.High = std::max(Plan.High, She->X + 0.5 * She->Long + (She->bStill ? 0.0 : 14.5 * Speed) + 12.0);
			}
		}
	}

	/** One try at it. Early: these had their last blow before it is seen. False, and one more of them, where the guns there are cannot do all of it. */
	inline bool TryBattle(const std::vector<FHull>& Hulls, uint32_t Seed, bool bTheyLie, std::vector<bool>& Early, FPlan& Plan)
	{
		LayLines(Hulls, Seed, bTheyLie, Plan);
		std::vector<FShip>& Ships = Plan.Ships;
		const int Many = static_cast<int>(Ships.size());
		uint32_t Cast = 100u;
		auto Dice = [&]() { return Throw(Seed, ++Cast); };
		// ---- Who is lost, when, and how she goes. ----
		std::vector<int> Doomed;
		for (int K = 0; K < Many; ++K) { if (Ships[static_cast<size_t>(K)].bLost) { Doomed.push_back(K); } }
		// (the small ones first: a battleship is the end of the battle)
		std::stable_sort(Doomed.begin(), Doomed.end(), [&](int A, int B) { return Ships[static_cast<size_t>(A)].Class > Ships[static_cast<size_t>(B)].Class; });
		int Blown = -1, Nth = 0;
		const int Later = static_cast<int>(std::count_if(Doomed.begin(), Doomed.end(), [&](int K) { return !Early[static_cast<size_t>(K)]; }));
		for (const int Which : Doomed)
		{
			FShip& She = Ships[static_cast<size_t>(Which)];
			const bool bLast = Which == Doomed.back();
			const double Luck = Dice(), Lasts = Dice(), Side = Dice(), Far = Dice(), Head = Dice(), Down = Dice();
			if (Early[static_cast<size_t>(Which)])
			{
				She.LostAt = -0.5 - 0.9 * Luck;
			}
			else
			{
				She.LostAt = Later == 1 ? 0.5 * (FirstBlow + LastBlow) + 0.4 * Luck : FirstBlow + (LastBlow - FirstBlow) * static_cast<double>(Nth) / static_cast<double>(Later - 1);
				++Nth;
				// (one at most blows up: her magazine, or a destroyer's torpedoes)
				She.bBlows = Blown < 0 && Luck < (bLast ? 0.55 : 0.2);
				if (She.bBlows) { Blown = Which; }
			}
			She.UnderAt = She.LostAt + Of(She.Class).Sinks * (She.bBlows ? 0.72 : 0.92 + 0.16 * Lasts);
			She.Lists = (Side < 0.62 ? 1.0 : -1.0) * (She.Side == 0 ? 1.0 : -1.0) * (26.0 + 34.0 * Far); // (most often toward the side she is hit on)
			She.Trims = (Head < 0.5 ? -1.0 : 1.0) * (6.0 + 11.0 * Down);
		}
		// ---- What strikes home, and when. ----
		std::vector<FHit> Wants;
		auto Want = [&](int Ship, double At, bool bMortal)
		{
			FHit One;
			One.Ship = Ship;
			One.At = At;
			One.bMortal = bMortal;
			One.Along = -0.62 + 1.16 * Dice();
			Wants.push_back(One);
		};
		int Guns[2] = { 0, 0 };
		for (const FShip& She : Ships) { Guns[She.Side] += She.HasGuns() ? 1 : 0; }
		for (int K = 0; K < Many; ++K)
		{
			const FShip& She = Ships[static_cast<size_t>(K)];
			if (She.bLost)
			{
				const double First = She.LostAt - 1.35 - 0.4 * Dice();
				if (First > Opens + Flies + 0.1) { Want(K, First, false); }
				Want(K, She.LostAt, true);
			}
			else if (Guns[1 - She.Side] > 0 && She.HasGuns() && Dice() < (Doomed.empty() ? 0.75 : 0.5))
			{
				Want(K, 2.3 + 5.2 * Dice(), false);
				if (She.Class == Battleship && Dice() < 0.5) { Want(K, 4.0 + 4.6 * Dice(), false); }
			}
		}
		std::stable_sort(Wants.begin(), Wants.end(), [](const FHit& A, const FHit& B) { return A.At < B.At; });
		// ---- Whose shells those are. Each is given to a ship that can have her guns on her by then, the blows that sink first. ----
		struct FWork { double At; int Target, Hit; };
		std::vector<std::vector<FWork>> Works(static_cast<size_t>(Many));
		auto Bears = [&](int From, int To, double At) { return std::clamp(BearingOf(Plan, From, To, At), -BearsMost, BearsMost); };
		/** How long a ship needs between two of her salvos, laid on these two. */
		auto Needs = [&](int Ship, const FWork& Before, const FWork& Then)
		{
			return Before.Target == Then.Target ? 0.6 * Of(Ships[static_cast<size_t>(Ship)].Class).Every : 0.5 + SwingTime(Bears(Ship, Then.Target, Then.At) - Bears(Ship, Before.Target, Before.At));
		};
		for (const bool bMortals : { true, false })
		{
			for (size_t H = 0; H < Wants.size(); ++H)
			{
				FHit& One = Wants[H];
				if (One.bMortal != bMortals || One.At < 0.0) { continue; }
				int Best = -1;
				double BestCost = 1e9;
				const FWork Work{ One.At - Flies, One.Ship, static_cast<int>(H) };
				for (int K = 0; K < Many; ++K)
				{
					const FShip& She = Ships[static_cast<size_t>(K)];
					const double Bearing = std::fabs(BearingOf(Plan, K, One.Ship, Work.At));
					if (She.Side == Ships[static_cast<size_t>(One.Ship)].Side || !She.HasGuns() || Work.At > She.LostAt - 0.15 || Bearing < BearsLeast || Bearing > BearsMost) { continue; }
					const std::vector<FWork>& Hers = Works[static_cast<size_t>(K)];
					bool bFree = true;
					for (const FWork& Other : Hers)
					{
						bFree = bFree && (Other.At < Work.At ? Work.At - Other.At >= Needs(K, Other, Work) : Other.At - Work.At >= Needs(K, Work, Other));
					}
					if (!bFree) { continue; }
					const double Cost = std::fabs(She.X - Ships[static_cast<size_t>(One.Ship)].X) + 90.0 * static_cast<double>(Hers.size())
						+ 160.0 * std::max(0, She.Class - Ships[static_cast<size_t>(One.Ship)].Class); // (a destroyer's shells do not sink a battleship while there is anyone else to)
					if (Cost < BestCost) { BestCost = Cost; Best = K; }
				}
				if (Best < 0)
				{
					if (bMortals) { Early[static_cast<size_t>(One.Ship)] = true; return false; }
					One.Ship = -1;
					continue;
				}
				Works[static_cast<size_t>(Best)].push_back(Work);
			}
		}
		for (std::vector<FWork>& Hers : Works) { std::stable_sort(Hers.begin(), Hers.end(), [](const FWork& A, const FWork& B) { return A.At < B.At; }); }
		// ---- Whom each ship's guns are laid on, all through it. ----
		auto Nearest = [&](int From, double At)
		{
			int Best = -1;
			double Least = 1e9;
			for (int K = 0; K < Many; ++K)
			{
				const FShip& She = Ships[static_cast<size_t>(K)];
				const double Bearing = std::fabs(BearingOf(Plan, From, K, std::max(At, 0.0)));
				if (She.Side == Ships[static_cast<size_t>(From)].Side || At > She.LostAt + 0.3 || Bearing < BearsLeast || Bearing > BearsMost) { continue; }
				const double Far = std::fabs(She.X - Ships[static_cast<size_t>(From)].X) + (She.Class == Carrier ? 400.0 : 0.0);
				if (Far < Least) { Least = Far; Best = K; }
			}
			return Best;
		};
		for (int K = 0; K < Many; ++K)
		{
			FShip& She = Ships[static_cast<size_t>(K)];
			if (!She.HasGuns()) { continue; }
			const std::vector<FWork>& Work = Works[static_cast<size_t>(K)];
			double Done = -9.0;
			auto Lay = [&](double From, int Target)
			{
				if (Target >= 0 && (She.Aims.empty() || She.Aims.back().Target != Target)) { She.Aims.push_back({ From, Target }); }
			};
			for (const FWork& One : Work)
			{
				Lay(She.Aims.empty() ? -9.0 : Done + 0.25, One.Target);
				Done = One.At;
			}
			if (Work.empty())
			{
				Lay(-9.0, Nearest(K, 0.0));
				// (and one with nothing to fire at has her guns out all the same)
				for (int To = 0; To < Many && She.Aims.empty(); ++To) { if (Ships[static_cast<size_t>(To)].Side != She.Side) { Lay(-9.0, To); } }
				Done = Opens;
			}
			// (and when that one is done for, the next)
			for (int Turn = 0; Turn < 4 && !She.Aims.empty(); ++Turn)
			{
				const double Sunk = Ships[static_cast<size_t>(She.Aims.back().Target)].LostAt + 0.45, From = std::max(Sunk, Done + 0.3);
				const int Next = Sunk < Ceases ? Nearest(K, From + 0.3) : -1;
				if (Next < 0) { break; }
				Lay(From, Next);
			}
		}
		// ---- The salvos. ----
		for (int K = 0; K < Many; ++K)
		{
			const FShip& She = Ships[static_cast<size_t>(K)];
			if (She.Aims.empty()) { continue; }
			const double Every = Of(She.Class).Every;
			std::vector<FSalvo> Hers;
			for (const FWork& One : Works[static_cast<size_t>(K)])
			{
				FSalvo Salvo;
				Salvo.Ship = K;
				Salvo.At = One.At;
				Salvo.Target = One.Target;
				Salvo.Hit = One.Hit;
				Hers.push_back(Salvo);
			}
			for (double At = Opens + 0.55 * Throw(She.Own, 7u); At < std::min(Ceases, She.LostAt - 0.1); At += Every * (0.88 + 0.24 * Dice()))
			{
				if (std::any_of(Hers.begin(), Hers.end(), [&](const FSalvo& Other) { return std::fabs(Other.At - At) < 0.58 * Every; })) { continue; }
				size_t Aim = 0;
				while (Aim + 1 < She.Aims.size() && She.Aims[Aim + 1].From <= At) { ++Aim; }
				const int Target = She.Aims[Aim].Target;
				const double Bearing = BearingOf(Plan, K, Target, At);
				if (std::fabs(Bearing) < BearsLeast || std::fabs(Bearing) > BearsMost || std::fabs(GunsAt(Plan, K, At) - Bearing) > 0.8) { continue; } // (she lies too far ahead or astern, or the guns are still coming round)
				if (At > Ships[static_cast<size_t>(Target)].LostAt + 0.6) { continue; } // (no one fires on a ship that is going down)
				FSalvo Salvo;
				Salvo.Ship = K;
				Salvo.At = At;
				Salvo.Target = Target;
				Hers.push_back(Salvo);
			}
			std::stable_sort(Hers.begin(), Hers.end(), [](const FSalvo& A, const FSalvo& B) { return A.At < B.At; });
			int Turn = Throw(She.Own, 8u) < 0.5 ? 0 : 1;
			for (FSalvo& Salvo : Hers)
			{
				Salvo.Half = Turn;
				Turn = 1 - Turn;
				// Where it falls: short of her and over her, farther off at first, and as many fewer as strike.
				const FShip& Hit = Ships[static_cast<size_t>(Salvo.Target)];
				const FPose There = ShipAt(Plan, Salvo.Target, Salvo.Lands());
				Salvo.Columns = std::max(Of(She.Class).Columns - (Salvo.Hit >= 0 ? 1 : 0), Salvo.Hit >= 0 ? 0 : 1);
				const double Heads = There.Turn / 57.29578, Wild = 1.0 - Smooth(1.0, 4.0, Salvo.At);
				double Over = Dice() < 0.5 ? -1.0 : 1.0;
				for (int C = 0; C < Salvo.Columns; ++C)
				{
					const double Along = (-0.42 + 0.84 * (static_cast<double>(C) + Dice()) / Salvo.Columns) * Hit.Long;
					double Off = Over * (0.5 * Hit.Beam + 1.15 * Of(She.Class).Column + 4.0 + (12.0 + 26.0 * Wild) * Dice());
					// (never on anybody's deck, now or while it stands: farther out, then)
					for (int Farther = 0; Farther < 6; ++Farther, Off += 6.0 * Over)
					{
						Salvo.X[static_cast<size_t>(C)] = There.X + std::cos(Heads) * Along - std::sin(Heads) * Off;
						Salvo.Y[static_cast<size_t>(C)] = There.Y + std::sin(Heads) * Along + std::cos(Heads) * Off;
						if (!LiesOnAny(Plan, Salvo.X[static_cast<size_t>(C)], Salvo.Y[static_cast<size_t>(C)], 0.9 * Of(She.Class).Column, Salvo.Lands())) { break; }
					}
					if (Wild < 0.7) { Over = -Over; }
				}
				Plan.Salvos.push_back(Salvo);
			}
		}
		std::stable_sort(Plan.Salvos.begin(), Plan.Salvos.end(), [](const FSalvo& A, const FSalvo& B) { return A.At < B.At; });
		// (the hits by time, without those nobody could make)
		std::vector<int> Now(Wants.size(), -1);
		for (size_t H = 0; H < Wants.size(); ++H)
		{
			if (Wants[H].Ship >= 0) { Now[H] = static_cast<int>(Plan.Hits.size()); Plan.Hits.push_back(Wants[H]); }
		}
		for (FSalvo& Salvo : Plan.Salvos) { if (Salvo.Hit >= 0) { Salvo.Hit = Now[static_cast<size_t>(Salvo.Hit)]; } }
		double End = Ceases + 2.2;
		for (const FShip& She : Ships) { if (She.bLost) { End = std::max(End, She.UnderAt + 0.9); } }
		Plan.HomeAt = End + Gathers;
		Plan.Until = End + Thins;
		for (int K = 0; K < Many; ++K) { Plan.High = std::max(Plan.High, ShipAt(Plan, K, Plan.HomeAt).X + 0.5 * Ships[static_cast<size_t>(K)].Long + 12.0); }
		return true;
	}

	/** The whole of it: who fires at whom, when, and what comes of it. (Where few sink many, the first of those is on fire and going down as it is first seen.) */
	inline FPlan PlanBattle(const std::vector<FHull>& Hulls, uint32_t Seed, bool bTheyLie = false)
	{
		FPlan Plan;
		std::vector<bool> Early(Hulls.size(), false);
		for (size_t Try = 0; Try <= Hulls.size() && !TryBattle(Hulls, Seed, bTheyLie, Early, Plan); ++Try) {}
		return Plan;
	}

	/** The last that is to be told of it can be: everybody who is lost has had her blow. */
	inline double ToldAt(const FPlan& Plan)
	{
		double Out = Decided;
		for (const FShip& She : Plan.Ships) { if (She.bLost) { Out = std::max(Out, She.LostAt + 0.3); } }
		return Out;
	}

	// ---------------------------------------------------------------- where at sea ----

	struct FRoom
	{
		bool bFound = false;
		double X = 0.0, Y = 0.0;   // where the plan's nought lies, map units
		double Heads = 0.0;        // the way both lines steer, degrees from north toward the east
		double Hand = 1.0;         // the enemy lies to the right of that, or (-1) to the left
		double Metre = 0.0;        // map units to a metre of the ships
	};

	/**
	 * Open water for it, as near the asked place as there is some, the ships as large as it has room for. ShoreOff(X, Y): how far the
	 * nearest shore is from a place on the map (map units; nought and less on land); IsOurs(X, Y): it is in the sea that is asked for.
	 * The lines lie across the picture, the enemy's on its far side, wherever that can be had. bTheyLie: the enemy lies at anchor,
	 * with the shore behind him.
	 */
	template <class TShore, class TOurs>
	FRoom FindRoom(const FPlan& Plan, double AskedX, double AskedY, double Reach, uint32_t Seed, bool bTheyLie, TShore&& ShoreOff, TOurs&& IsOurs)
	{
		// (A picture is wider than it is high: two lines that steer up it are seen from twice as far away. So they go nearly east or
		// west where that finds room at a fair size, and only then more steeply.)
		struct FTry { double Metre, From, To; };
		static const FTry Tries[] = { { 0.095, 0.0, 30.0 }, { 0.080, 0.0, 30.0 }, { 0.067, 0.0, 30.0 }, { 0.095, 30.0, 50.0 }, { 0.080, 30.0, 50.0 }, { 0.067, 30.0, 50.0 }, { 0.056, 0.0, 30.0 }, { 0.045, 0.0, 30.0 },
			{ 0.056, 30.0, 50.0 }, { 0.045, 30.0, 50.0 }, { 0.080, 50.0, 90.0 }, { 0.067, 50.0, 90.0 }, { 0.056, 50.0, 90.0 }, { 0.045, 50.0, 90.0 } };
		static const double Turns[] = { 0.0, 14.0, -14.0, 28.0, -28.0, 44.0, -44.0, 62.0, -62.0, 90.0 };
		const double Long = Plan.High - Plan.Low, Off = 0.5 * (Plan.High + Plan.Low), Wide = Plan.Wide();
		const bool bEast = Throw(Seed, 41u) < 0.5;
		auto Fits = [&](double X, double Y, double Heads, double Metre)
		{
			// (a net of points over it, each clear by as much as lies between them)
			const double A = Heads / 57.29578, C = std::cos(A), S = std::sin(A);
			const double HalfLong = 0.5 * Long * Metre, HalfWide = 0.5 * Wide * Metre;
			const int Rows = 5, Steps = std::max(3, static_cast<int>(std::ceil(4.0 * HalfLong / HalfWide)) + 1);
			const double Gap = 0.5 * std::hypot(2.0 * HalfLong / (Steps - 1), 0.5 * HalfWide);
			for (int J = 0; J < Steps; ++J)
			{
				for (int K = 0; K < Rows; ++K)
				{
					const double Along = -HalfLong + 2.0 * HalfLong * J / (Steps - 1), Aside = 0.5 * HalfWide * (K - 2);
					// (north is up the map, against its Y; east is its X)
					if (ShoreOff(X + S * Along + C * Aside, Y - C * Along + S * Aside) < Gap) { return false; }
				}
			}
			return true;
		};
		FRoom Out;
		// (off a harbour first as near to it as it goes)
		const int Tried = static_cast<int>(sizeof(Tries) / sizeof(Tries[0])), Rounds = bTheyLie ? 3 : 1;
		for (int N = 0; N < Rounds * Tried; ++N)
		{
			const FTry& Try = Tries[N % Tried];
			const double Metre = Try.Metre, HalfWide = 0.5 * Wide * Metre, Within = Reach * (N / Tried + 1) / Rounds;
			for (double Ring = 0.0; Ring <= Within; Ring += 6.0)
			{
				const int Ways = Ring > 0.0 ? std::max(8, static_cast<int>(Ring * 0.8)) : 1;
				for (int W = 0; W < Ways; ++W)
				{
					const double Way = 6.283185 * (W + Throw(Seed, 42u)) / Ways, X = AskedX + Ring * std::cos(Way), Y = AskedY + Ring * std::sin(Way);
					if (ShoreOff(X, Y) < HalfWide || !IsOurs(X, Y)) { continue; }
					for (const double Turn : Turns)
					{
						const double Heads = (bEast ? 90.0 : 270.0) + Turn, Steep = std::fabs(Turn);
						if (Steep < Try.From || Steep >= Try.To + 0.5 || !Fits(X, Y, Heads, Metre)) { continue; }
						Out.bFound = true;
						Out.Heads = Heads;
						Out.Metre = Metre;
						// (to the right of the course is north of it when it goes west)
						const double A = Heads / 57.29578;
						Out.Hand = -std::sin(A) >= 0.0 ? 1.0 : -1.0;
						if (bTheyLie)
						{
							const double Right = ShoreOff(X + std::cos(A) * HalfWide, Y + std::sin(A) * HalfWide), Left = ShoreOff(X - std::cos(A) * HalfWide, Y - std::sin(A) * HalfWide);
							Out.Hand = Right <= Left ? 1.0 : -1.0;
						}
						Out.X = X - std::sin(A) * Off * Metre;
						Out.Y = Y + std::cos(A) * Off * Metre;
						return Out;
					}
				}
			}
		}
		return Out;
	}
}
