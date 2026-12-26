#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "Campaign/MapFight.h"

/**
 * (Release 2, tc.Map.TrueFight.) A LANDING, SEEN. An attack from over the sea is fought on the beach it comes in on: the ships'
 * guns on those who hold it, their shells in the water among the boats, then the ramps go down and the men run up the sand.
 * Won, they go on inland; lost, those who are left run back to their boats, and the boats back off.
 *
 * As in MapFight.h all of it is plain numbers, for the game and for Tools/map_fight alike. Here is what is different: the
 * beach (FBeach: which of the places tried along a coast is the best one), and who comes in which boat (PlanLanding). How
 * boats and men move stands with the other battles' figures in MapFight.h (BoatAt, PoseAshore).
 *
 * Metres are counted along one straight way, from out at sea over the sand to those who hold it; Y to its right.
 */
namespace TheaterMapFight
{
	constexpr double LaneStep = 1.2;    // metres between the lines a beach is felt out by
	constexpr int LaneMost = 14;        // so many of them to either side of its middle
	constexpr double BeachLeast = 13.8; // metres of beach that three boats need beside each other
	constexpr double SeaBefore = 15.0, SandBehind = 11.0; // metres of water before the sand, and of dry land behind it
	constexpr double ManSize = 1.55;    // (as large as MapArmies.h musters them)
	constexpr double StandLeast = 20.0, StandMost = 64.0; // how far up from the water those who hold it stand

	/** A beach felt out: for each line across it (from the left) how far along the way the water ends. */
	struct FBeach
	{
		std::vector<double> Ends;  // of the lines that are good for a boat, one beside the other
		double First = 0.0;        // the Y of the first of them
		double Middle() const { return First + 0.5 * LaneStep * (static_cast<double>(Ends.size()) - 1.0); }
		double Wide() const { return Ends.empty() ? 0.0 : LaneStep * static_cast<double>(Ends.size()); }
		double Mean() const
		{
			double Sum = 0.0;
			for (const double End : Ends) { Sum += End; }
			return Ends.empty() ? 0.0 : Sum / static_cast<double>(Ends.size());
		}
		/** How much it winds: the mean of how far its water's edge is off the middle of it. */
		double Winds() const
		{
			const double Mid = Mean();
			double Sum = 0.0;
			for (const double End : Ends) { Sum += std::fabs(End - Mid); }
			return Ends.empty() ? 0.0 : Sum / static_cast<double>(Ends.size());
		}
		/** The land's beginning on the line nearest to there. */
		double EndAt(double Y) const
		{
			const int Of = static_cast<int>(std::lround((Y - First) / LaneStep));
			return Ends.empty() ? 0.0 : Ends[static_cast<size_t>(std::min(std::max(Of, 0), static_cast<int>(Ends.size()) - 1))];
		}
		/** The first of the land under a boat so wide that comes in there. */
		double EndUnder(double Y, double Beam) const
		{
			double Least = 1e9;
			for (size_t K = 0; K < Ends.size(); ++K)
			{
				if (std::fabs(First + LaneStep * static_cast<double>(K) - Y) <= 0.5 * Beam + 0.75 * LaneStep) { Least = std::min(Least, Ends[K]); }
			}
			return Least < 1e8 ? Least : Mean();
		}
	};

	/** Feels out the beach across a way: IsLand(X, Y) with X = 0 where the coast was struck. Every so many lines only (for a first look). */
	template <class TLand>
	bool FeelBeach(TLand&& IsLand, int Every, FBeach& Out)
	{
		// (the middle first, then a little to either side: most places are out at once)
		auto End = [&](double Y, double& OutX)
		{
			const double Step = Every > 1 ? 1.1 : 0.5; // (the second look sees a spit of sand no wider than a boat's bow)
			double X = -8.0 - SeaBefore;
			for (; X < 9.0 && !IsLand(X, Y); X += Step) {}
			if (X < -8.0 || X >= 9.0)
			{
				return false;
			}
			for (double In = 1.4; In <= SandBehind; In += 1.6)
			{
				if (!IsLand(X + In, Y)) { return false; }
			}
			// (to within a hand's breadth, so that every boat's bow is at the water's own edge)
			double Wet = X - Step, Dry = X;
			for (int K = 0; K < 3; ++K) { (IsLand(0.5 * (Wet + Dry), Y) ? Dry : Wet) = 0.5 * (Wet + Dry); }
			OutX = Dry;
			return true;
		};
		double Tried = 0.0;
		if (!End(0.0, Tried) || !End(-5.0, Tried) || !End(5.0, Tried))
		{
			return false;
		}
		std::vector<double> Now;
		double From = 0.0, Last = 0.0;
		FBeach Best;
		auto Close = [&]()
		{
			if (Now.size() > Best.Ends.size()) { Best.Ends = Now; Best.First = From; }
			Now.clear();
		};
		for (int K = -LaneMost; K <= LaneMost; K += Every)
		{
			const double Y = LaneStep * K;
			double X = 0.0;
			const bool bGood = End(Y, X);
			if (bGood && !Now.empty() && std::fabs(X - Last) > 1.9 * Every) { Close(); } // (a step in the coast: a boat would lie across it)
			if (!bGood) { Close(); continue; }
			if (Now.empty()) { From = Y; }
			for (int J = 1; J < Every && !Now.empty(); ++J) { Now.push_back(Last + (X - Last) * J / Every); }
			Now.push_back(X);
			Last = X;
		}
		Close();
		Out = Best;
		return Out.Wide() >= BeachLeast;
	}

	/** What is known of a landing before it is seen. */
	struct FLandingAsk
	{
		FBeach Beach;                  // (its Ends along the way that is counted from out at sea)
		std::vector<FThing> Things;    // the army that comes, as it will stand round its flag
		double Reach = 7.0;
		double Water = 48.0;           // how much open water there is before it
		double Gap = 60.0;             // how far along the way those who hold the beach stand
		double Against = 7.0;          // and how far from there toward the water
		std::vector<FThing> Theirs;    // none: nobody holds it
		double TheirReach = 7.0;
		double Toward = 0.0;
		bool bWon = true, bYielded = false;
		double Loss = 0.1, TheirLoss = 0.1;
		int TheirGuns = 0;
		uint32_t Seed = 1;
	};

	inline FPlan PlanLanding(const FLandingAsk& Ask)
	{
		FPlan Out;
		const bool bAlone = Ask.Theirs.empty();
		Out.bWon = Ask.bWon;
		Out.bYielded = Ask.bWon && (Ask.bYielded || bAlone);
		Out.Toward = Ask.Toward;
		Out.Seed = Ask.Seed;
		Out.Lead = LandLead;
		Out.HandsAt = LandLead + (Out.bYielded ? 3.6 : Hands);
		Out.Shore = Ask.Beach.Mean();
		uint32_t Drawn = 100u;
		auto Luck = [&]() { return Throw(Ask.Seed, ++Drawn); };
		auto Bell = [&]() { return (Luck() + Luck() + Luck() - 1.5) / 1.5; };

		// ---- Who comes: two tanks at most, and men; and in how many boats, as the beach is wide. ----
		std::vector<FThing> Tanks, Men;
		for (const FThing& One : Ask.Things)
		{
			if (IsVehicle(One.What))
			{
				if (Tanks.size() < 2) { Tanks.push_back(One); }
			}
			else if (IsMan(One.What) || One.What == EWhat::Rider)
			{
				Men.push_back(One);
				Men.back().What = One.What == EWhat::Rider ? EWhat::Rifleman : One.What; // (the horses stay on the other side)
			}
		}
		constexpr double Between = 1.3;
		if (Ask.Water < 14.0 + 5.0)
		{
			Tanks.clear(); // (a narrow water: no room for the big boats)
		}
		int Big = static_cast<int>(Tanks.size()), Small = std::min(std::max((static_cast<int>(Men.size()) + 6) / 7, 3), 5);
		const FBoat Of[2] = { FBoat(), []() { FBoat B; B.bBig = true; return B; }() };
		auto Wide = [&]() { return Small * Of[0].Beam() + Big * Of[1].Beam() + (Small + Big - 1) * Between; };
		while (Wide() > Ask.Beach.Wide() - 0.6 && Small + Big > 3)
		{
			(Big > 1 || Small <= 2 ? Big : Small) -= 1;
		}
		if (Wide() > Ask.Beach.Wide() - 0.6 && Big > 0)
		{
			Small += Big;
			Big = 0;
		}
		Tanks.resize(static_cast<size_t>(Big));
		// (seven to a boat, and never one that comes half empty)
		const int Aboard = Small * 7;
		for (int K = static_cast<int>(Men.size()); K < Aboard - Small; ++K)
		{
			const double Far = Ask.Reach * std::sqrt((K + 0.5) / Aboard), Round = 2.399963 * K;
			FThing One;
			One.What = EWhat::Rifleman;
			One.X = 0.9 * Far * std::cos(Round);
			One.Y = 0.9 * Far * std::sin(Round);
			One.Turn = 16.0 * (Luck() - 0.5);
			One.Size = Men.empty() ? ManSize : Men[0].Size;
			Men.push_back(One);
		}
		Men.resize(static_cast<size_t>(std::min(static_cast<int>(Men.size()), Aboard)));

		// ---- The boats, side by side: the big ones among the small. ----
		{
			double Y = Ask.Beach.Middle() - 0.5 * Wide();
			const int All = Small + Big, FirstBig = Big == 1 ? All / 2 : 1;
			for (int K = 0; K < All; ++K)
			{
				FBoat B;
				B.bBig = (Big > 0 && K == FirstBig) || (Big > 1 && K == All - 2);
				B.Own = Ask.Seed * 613u + static_cast<uint32_t>(K) * 71u + 3u;
				B.Y = Y + 0.5 * B.Beam();
				Y += B.Beam() + Between;
				B.Ground = Ask.Beach.EndUnder(B.Y, B.Beam()) - 0.5;
				B.Late = LandLead - 0.15 + 0.5 * Throw(B.Own, 1u) + (B.bBig ? 0.25 : 0.0);
				B.Room = std::max(Ask.Water - B.Long() - 1.5, 3.0);
				B.Far = std::min(13.0 + 3.0 * Throw(B.Own, 2u), B.Room);
				B.Leaves = Ask.bWon ? Out.HandsAt + 1.2 + 1.6 * Throw(B.Own, 3u) : LandBack + 0.15 + 0.5 * Throw(B.Own, 3u);
				Out.Boats.push_back(B);
			}
		}
		// (thrown back: one of them never gets there, neither the first nor a tank's)
		if (!Ask.bWon)
		{
			std::vector<int> Of1;
			for (int K = 0; K < static_cast<int>(Out.Boats.size()); ++K) { if (!Out.Boats[static_cast<size_t>(K)].bBig) { Of1.push_back(K); } }
			if (Of1.size() > 2)
			{
				FBoat& B = Out.Boats[static_cast<size_t>(Of1[static_cast<size_t>(Luck() * Of1.size()) % Of1.size()])];
				B.HitAt = 1.0 + 0.45 * Luck();
			}
		}

		// ---- Everybody in his place aboard: those from the left of the army in the boats on the left, those of its front by the ramp. ----
		FColumn Way;
		Way.bOnward = Ask.bWon;
		// (on the sand in the middle of the way, also where the water's edge winds)
		Way.From = std::max(Ask.Beach.EndAt(0.0), Out.Shore) + 2.5;
		// (closest: some six metres between the two; where nobody stands, a little way up from the water)
		Way.To = bAlone ? Out.Shore + Ask.Reach + 5.0 : std::max(Ask.Gap - Ask.Against - Ask.Reach - 6.0, Out.Shore + 0.9 * Ask.Reach);
		if (!Ask.bWon)
		{
			Way.To = Out.Shore + std::min(0.62 * (Way.To - Out.Shore), 15.0); // (they are held on the sand)
		}
		Way.To = std::max(Way.To, Way.From + 2.0);
		Out.Columns.push_back(Way);
		auto Board = [&](const FThing& One, int Boat, double Back, double Aside, double After)
		{
			const FBoat& B = Out.Boats[static_cast<size_t>(Boat)];
			FFigure F;
			F.What = One.What;
			F.Column = 0;
			F.Boat = Boat;
			F.X = One.X;
			F.Y = One.Y;
			F.Turn = One.Turn;
			F.Size = One.Size;
			F.Own = Ask.Seed * 977u + static_cast<uint32_t>(Out.Figures.size()) * 131u + 7u;
			F.Back = Back;
			F.Aside = Aside;
			F.Off = B.Late + 0.26 + After + 0.07 * Throw(F.Own, 3u);
			if (B.HitAt >= 0.0) { F.HitAt = B.HitAt + 0.02 + 0.3 * Throw(F.Own, 4u); F.Off = 1e6; }
			Out.Figures.push_back(F);
		};
		std::stable_sort(Tanks.begin(), Tanks.end(), [](const FThing& A, const FThing& B) { return A.Y < B.Y; });
		std::stable_sort(Men.begin(), Men.end(), [](const FThing& A, const FThing& B) { return A.Y < B.Y; });
		{
			size_t Tank = 0;
			for (int K = 0; K < static_cast<int>(Out.Boats.size()); ++K)
			{
				if (Out.Boats[static_cast<size_t>(K)].bBig && Tank < Tanks.size()) { Board(Tanks[Tank++], K, 5.6, 0.0, 0.10); }
			}
			size_t Next = 0;
			int Left = Small;
			for (int K = 0; K < static_cast<int>(Out.Boats.size()); ++K)
			{
				if (Out.Boats[static_cast<size_t>(K)].bBig) { continue; }
				const size_t Many = (Men.size() - Next + static_cast<size_t>(Left) - 1) / static_cast<size_t>(Left);
				--Left;
				std::vector<FThing> Here(Men.begin() + static_cast<long>(Next), Men.begin() + static_cast<long>(Next + Many));
				Next += Many;
				std::stable_sort(Here.begin(), Here.end(), [](const FThing& A, const FThing& B) { return A.X > B.X; });
				for (size_t J = 0; J < Here.size(); J += 2)
				{
					// (two abreast; the one whose place is on the left stands on the left)
					const bool bPair = J + 1 < Here.size();
					const size_t Port = bPair && Here[J + 1].Y < Here[J].Y ? J + 1 : J;
					const double Row = static_cast<double>(J / 2);
					Board(Here[Port], K, 1.5 + 1.75 * Row, bPair ? -0.72 : 0.0, 0.21 * Row);
					if (bPair) { Board(Here[Port == J ? J + 1 : J], K, 1.75 + 1.75 * Row, 0.72, 0.21 * Row + 0.08); }
				}
			}
		}
		Out.Attackers = static_cast<int>(Out.Figures.size());
		for (const FThing& One : Ask.Theirs)
		{
			if (static_cast<int>(Out.Figures.size()) >= MostFigures) { break; }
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

		// ---- Who is hit: on the ramps and on the sand, and those who hold it by the ships' guns and by those who come. ----
		auto Hit = [&](bool bOurs, bool bVehicles, double Share, int Least)
		{
			std::vector<int> Of1;
			for (int K = bOurs ? 0 : Out.Attackers; K < (bOurs ? Out.Attackers : static_cast<int>(Out.Figures.size())); ++K)
			{
				const FFigure& F = Out.Figures[static_cast<size_t>(K)];
				if (F.HitAt < 0.0 && (bVehicles ? IsVehicle(F.What) || F.What == EWhat::Gun : IsMan(F.What) || F.What == EWhat::Rider)) { Of1.push_back(K); }
			}
			const int All = static_cast<int>(Of1.size());
			const int Many = std::min(std::max(static_cast<int>(std::lround(All * Share)), std::min(Least, All)), All > 1 ? All - 1 : All * (Least > 0 ? 1 : 0));
			for (int K = 0; K < Many; ++K)
			{
				const int At = K + static_cast<int>(Luck() * (All - K)) % std::max(All - K, 1);
				std::swap(Of1[static_cast<size_t>(K)], Of1[static_cast<size_t>(At)]);
				FFigure& F = Out.Figures[static_cast<size_t>(Of1[static_cast<size_t>(K)])];
				const double From = bOurs ? F.Off + (bVehicles ? 1.3 : 0.45) : 0.7, To = LandLead + (bOurs ? (Ask.bWon ? 3.6 : 4.4) : 3.9);
				F.HitAt = From + (To - From) * (bOurs ? std::pow(Luck(), 1.25) : (K + 0.15 + 0.7 * Luck()) / Many);
			}
		};
		const double Loss = std::min(std::max(Ask.Loss, 0.0), 1.0), TheirLoss = std::min(std::max(Ask.TheirLoss, 0.0), 1.0);
		if (!Out.bYielded)
		{
			Hit(true, true, Ask.bWon ? 1.4 * Loss : 0.5 + Loss, Ask.bWon ? 0 : 1);
			Hit(true, false, Ask.bWon ? 0.10 + 1.2 * Loss : 0.30 + Loss, Ask.bWon ? 2 : 4);
			Hit(false, true, Ask.bWon ? 0.35 + 0.8 * TheirLoss : 1.2 * TheirLoss, Ask.bWon ? 1 : 0);
			Hit(false, false, Ask.bWon ? 0.35 + 0.8 * TheirLoss : 0.06 + TheirLoss, Ask.bWon ? 2 : 0);
		}

		// ---- The ships' guns, on those who hold the beach until the first men are on it; and the defenders' guns, in the water. ----
		{
			const int Ours = bAlone ? 5 : Out.bYielded ? 7 : 13;
			for (int K = 0; K < Ours; ++K)
			{
				FShell S;
				S.At = 0.05 + (K < Ours - 3 ? 2.4 : 4.4) * (K + 0.9 * Luck()) / Ours;
				S.X = 1.0 + 7.5 * Bell();
				S.Y = (Ask.TheirReach + 3.5) * Bell();
				S.Size = 1.0 + 0.5 * Luck();
				S.bFire = K % 5 == 2;
				Out.Shells.push_back(S);
			}
			const int Back = Out.bYielded ? 0 : std::min(8 + 2 * Ask.TheirGuns + (Ask.bWon ? 0 : 3), MostShells - Ours);
			for (int K = 0; K < Back; ++K)
			{
				FShell S;
				S.At = 0.25 + 4.6 * (K + 0.8 * Luck()) / Back;
				S.Column = AtSea;
				const FBoat& B = Out.Boats[static_cast<size_t>(Luck() * Out.Boats.size()) % Out.Boats.size()];
				const FBoatPose There = BoatAt(Out, static_cast<int>(&B - Out.Boats.data()), S.At);
				// (close beside a boat, or in its wake: one that strikes has a boat of its own; and later among those on the sand)
				S.X = K % 4 == 3 && S.At > LandLead + 1.0 ? Out.Shore + 2.0 + 7.0 * Luck() : There.X - B.Long() * (0.1 + 1.1 * Luck());
				S.Y = B.Y + (Luck() < 0.5 ? -1.0 : 1.0) * (0.5 * B.Beam() + 0.7 + 1.6 * Luck());
				S.Size = 0.75 + 0.4 * Luck();
				Out.Shells.push_back(S);
			}
			std::stable_sort(Out.Shells.begin(), Out.Shells.end(), [](const FShell& A, const FShell& B) { return A.At < B.At; });
		}

		// ---- The tanks and the guns: those on land from the first moment, the others once they are off their boats. ----
		if (!Out.bYielded)
		{
			for (int K = 0; K < static_cast<int>(Out.Figures.size()); ++K)
			{
				const FFigure& F = Out.Figures[static_cast<size_t>(K)];
				const bool bOurs = K < Out.Attackers;
				if (!HasGun(F.What)) { continue; }
				const int First = bOurs ? Out.Attackers : 0, Many = bOurs ? static_cast<int>(Out.Figures.size()) - Out.Attackers : Out.Attackers;
				const double Until = std::min(F.HitAt >= 0.0 ? F.HitAt : 99.0, LandLead + (bOurs ? (Ask.bWon ? Decides : Decides + 1.4) : (Ask.bWon ? Decides - 0.9 : Decides + 2.2)));
				for (double T = bOurs ? F.Off + 0.9 + 0.4 * Throw(F.Own, 21u) : 0.8 + 1.0 * Throw(F.Own, 21u); T < Until; T += 1.15 + 0.7 * Luck())
				{
					FShot S;
					S.At = T;
					S.By = K;
					S.X = 5.0 * Bell();
					S.Y = 7.0 * Bell();
					S.On = First + static_cast<int>(Luck() * Many) % Many;
					const FFigure& Aim = Out.Figures[static_cast<size_t>(S.On)];
					if (Aim.HitAt >= 0.0 && Aim.HitAt < T) { S.On = -1; }
					Out.Shots.push_back(S);
				}
			}
			std::stable_sort(Out.Shots.begin(), Out.Shots.end(), [](const FShot& A, const FShot& B) { return A.At < B.At; });
		}
		return Out;
	}

	constexpr double EscortLong = 37.0, EscortBeam = 3.9, EscortHigh = 9.0; // the destroyer, in metres of the army's: a third of her true size beside the men, as ships on the map are
	/** What it takes to find her a place: the beach, whom she fires at, and the picture the landing is seen in. */
	struct FEscortAsk
	{
		double Edge = 46.0, Middle = 0.0, Wide = 20.0; // the water's edge along the way, the beach's middle and its breadth
		double AimX = 80.0, AimY = 0.0;                // those who hold it
		double EyeX = 60.0, EyeY = 0.0, Far = 130.0;   // what the eye looks at, and from how far
		double Pitch = 46.0, North = 0.0;              // how steeply down, and the way up the picture in degrees to the right of the way inland
	};
	/** Where a place is in the picture: -1 to 1 across it, and -1 to 1 up it. */
	inline void InPicture(const FEscortAsk& Ask, double X, double Y, double High, double& OutAcross, double& OutUp)
	{
		constexpr double HalfAcross = 0.3839, HalfUp = 0.2159; // (the eye sees 42 degrees across)
		const double N = Ask.North / 57.29578, P = Ask.Pitch / 57.29578, DX = X - Ask.EyeX, DY = Y - Ask.EyeY;
		const double Beyond = DX * std::cos(N) + DY * std::sin(N), Beside = DY * std::cos(N) - DX * std::sin(N);
		const double Deep = std::max(Ask.Far + Beyond * std::cos(P) - High * std::sin(P), 1.0);
		OutAcross = Beside / (HalfAcross * Deep);
		OutUp = (Beyond * std::sin(P) + High * std::cos(P)) / (HalfUp * Deep);
	}
	/** Whether those who hold the beach are in that picture, all round their flag. */
	inline bool AimInPicture(const FEscortAsk& Ask, double Reach)
	{
		for (int K = 0; K < 4; ++K)
		{
			double Across = 0.0, Up = 0.0;
			InPicture(Ask, Ask.AimX + (K == 0 ? Reach : K == 1 ? -Reach : 0.0), Ask.AimY + (K == 2 ? Reach : K == 3 ? -Reach : 0.0), 0.0, Across, Up);
			if (std::fabs(Across) > 0.92 || Up > 0.84 || Up < -0.78) { return false; }
		}
		return true;
	}
	/**
	 * A place for her off the beach: all of her on open water, with room ahead to steam on, clear of the lanes the boats use and in the
	 * picture from bow to stern, her side to those she fires at so that every turret bears. IsSea(X, Y): open water she may lie in.
	 */
	template <class TSea>
	bool PlaceEscort(const FEscortAsk& Ask, TSea&& IsSea, FPlan& Plan)
	{
		Plan.Escort = FEscort();
		if (Plan.Boats.empty())
		{
			return false;
		}
		FEscort Her;
		// (until the last of the boats is out of sight; and how far out those come)
		double Lane = Ask.Edge;
		Her.Until = 0.0;
		for (size_t K = 0; K < Plan.Boats.size(); ++K)
		{
			const FBoat& B = Plan.Boats[K];
			Her.Until = std::max(Her.Until, B.Leaves + BoatGoes);
			Lane = std::min(Lane, std::min(BoatAt(Plan, static_cast<int>(K), 0.0).X, BoatAt(Plan, static_cast<int>(K), B.Leaves + BoatGoes).X) - B.Long() - 1.5);
		}
		const double Ahead = 0.5 * EscortLong + EscortPace * Her.Until + 2.0, Astern = -0.5 * EscortLong - 2.0;
		struct FPlace { double X, Y, Heads, Bears, Good; };
		std::vector<FPlace> Places;
		for (const double Off : { 24.0, 28.0, 32.0, 36.0, 40.0, 44.0, 48.0 })
		{
			for (const double Side : { 0.0, 9.0, -9.0, 18.0, -18.0, 27.0, -27.0, 36.0, -36.0, 45.0, -45.0 })
			{
				for (const double Turn : { 90.0, -90.0, 70.0, -70.0, 110.0, -110.0, 50.0, -50.0, 130.0, -130.0 })
				{
					FPlace Here{ Ask.Edge - Off, Ask.Middle + Side, Turn, 0.0, 0.0 };
					const double A = Turn / 57.29578, C = std::cos(A), S = std::sin(A);
					// (every turret bears: from two points before her beam to three abaft it)
					double Bears = std::atan2(Ask.AimY - Here.Y, Ask.AimX - Here.X) * 57.29578 - Turn;
					Bears -= 360.0 * std::round(Bears / 360.0);
					if (std::fabs(Bears) < 48.0 || std::fabs(Bears) > 132.0) { continue; }
					Here.Bears = Bears;
					// (in the picture as the boats come in and as they leave again)
					double Out = 0.0;
					for (const double Along : { -0.5 * EscortLong, 0.0, 0.5 * EscortLong + 0.6 * EscortPace * Her.Until })
					{
						for (const double High : { 0.0, EscortHigh })
						{
							double Across = 0.0, Up = 0.0;
							InPicture(Ask, Here.X + C * Along, Here.Y + S * Along, High * (Along == 0.0 ? 1.0 : 0.4), Across, Up);
							Out = std::max(Out, std::max(std::fabs(Across) / 0.94, Up > 0.0 ? Up / 0.90 : -Up / 0.80));
						}
					}
					if (Out > 1.0) { continue; }
					// (clear of the boats)
					bool bClear = true;
					for (double Along = Astern; bClear && Along <= Ahead; Along += 2.0)
					{
						for (const double Beam : { -0.5 * EscortBeam - 1.0, 0.5 * EscortBeam + 1.0 })
						{
							const double X = Here.X + C * Along - S * Beam, Y = Here.Y + S * Along + C * Beam;
							bClear = bClear && !(X > Lane && std::fabs(Y - Ask.Middle) < 0.5 * Ask.Wide + 1.5);
						}
					}
					if (!bClear) { continue; }
					// (behind the boats or beside them, her broadside to the beach, and no nearer the picture's edge than she must be)
					Here.Good = -0.05 * std::fabs(std::fabs(Bears) - 90.0) - 0.06 * std::fabs(std::fabs(Turn) - 90.0) - 0.05 * std::fabs(Off - 38.0) - 5.0 * std::max(Out - 0.7, 0.0);
					Places.push_back(Here);
				}
			}
		}
		std::stable_sort(Places.begin(), Places.end(), [](const FPlace& A, const FPlace& B) { return A.Good > B.Good; });
		for (const FPlace& Here : Places)
		{
			const double A = Here.Heads / 57.29578, C = std::cos(A), S = std::sin(A);
			bool bWet = true;
			for (double Along = Astern - 2.0; bWet && Along <= Ahead + 2.0; Along += 1.5)
			{
				for (const double Beam : { -0.5 * EscortBeam - 2.5, 0.5 * EscortBeam + 2.5, -0.5 * EscortBeam, 0.5 * EscortBeam, 0.0 })
				{
					bWet = bWet && IsSea(Here.X + C * Along - S * Beam, Here.Y + S * Along + C * Beam);
				}
			}
			// (and nothing but water between her and the boats)
			for (double T = 0.0; bWet && T <= 1.0; T += 0.1)
			{
				bWet = IsSea(Here.X + (Ask.Edge - 6.0 - Here.X) * T, Here.Y + (Ask.Middle - Here.Y) * T);
			}
			if (!bWet) { continue; }
			Her.bThere = true;
			Her.X = Here.X;
			Her.Y = Here.Y;
			Her.Heads = Here.Heads;
			Her.Bears = Here.Bears;
			// Every other shell that falls on those who hold the beach is hers, a second on its way; and then she fires inland, over the men.
			bool bHers = true;
			double Last = -1.0;
			for (const FShell& One : Plan.Shells)
			{
				if (One.Column == AtSea) { continue; }
				if (One.At - 0.9 < VeilGathers + 0.1) { continue; } // (from others, farther out: she is still in the mist)
				if (bHers) { Last = One.At - 0.9; Her.Fires.push_back(Last); }
				bHers = !bHers;
			}
			const double Stops = Plan.bYielded ? 0.0 : Plan.bWon ? Plan.HandsAt - 0.3 : LandBack;
			for (double T = Last + 1.3; T < Stops; T += 1.1 + 0.5 * Throw(Plan.Seed, 400u + static_cast<uint32_t>(Her.Fires.size()))) { Her.Fires.push_back(T); }
			Plan.Escort = Her;
			return true;
		}
		return false;
	}
}
