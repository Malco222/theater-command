#include "Battle/ShipCrewStations.h"

#include "Battle/LandJson.h"
#include "Battle/ShipCrewMen.h"

#include <algorithm>
#include <cmath>

namespace ShipCrew
{
	namespace
	{
		constexpr double Degree = 3.14159265358979 / 180.0;

		Place PlaceOf(const LandJson::Json& At, size_t First = 0)
		{
			return { 0.01 * At.At(First).Num(), 0.01 * At.At(First + 1).Num(), 0.01 * At.At(First + 2).Num() };
		}
		/** So that a berth's place in Of is right again: from the berths themselves. */
		void Number(Stations& Out, size_t Posts)
		{
			Out.Of.assign(Posts, { -1, -1 });
			for (size_t K = 0; K < Out.Berths.size(); ++K)
			{
				const Berth& B = Out.Berths[K];
				Out.Of[static_cast<size_t>(B.Post)][B.How == Berth::Is::Below ? 1 : 0] = static_cast<int>(K);
			}
		}
	}

	bool ReadStations(const std::string& Json, uint32_t NearPoints, size_t Posts, Stations& Out, std::string& OutError)
	{
		Out = Stations();
		LandJson::Json File;
		if (!LandJson::Parse(Json, File, OutError)) return false;
		if (static_cast<uint32_t>(File["near_points"].Num()) != NearPoints || static_cast<size_t>(File["men"].Num()) != Posts)
		{
			OutError = "her stations are of another crew file";
			return false;
		}
		for (const LandJson::Json& D : File["doors"].Items)
		{
			Doorway Door;
			Door.Sill = PlaceOf(D["at"]);
			Door.OutX = D["out"].At(0).Num();
			Door.OutY = D["out"].At(1).Num();
			Door.bShut = !D["open"].Truth(true);
			if (const LandJson::Json& Leaf = D["leaf"]; Leaf.Count() == 4)
			{
				Door.Wide = 0.01 * Leaf.At(0).Num();
				Door.High = 0.01 * Leaf.At(1).Num();
				Door.Foot = 0.01 * Leaf.At(2).Num();
				Door.Proud = 0.01 * Leaf.At(3).Num();
			}
			Out.Doors.push_back(Door);
		}
		for (const LandJson::Json& L : File["ladders"].Items)
		{
			Ladder One;
			One.Foot = PlaceOf(L["at"]);
			One.OutX = L["out"].At(0).Num();
			One.OutY = L["out"].At(1).Num();
			One.Top = 0.01 * L["top"].Num();
			One.bThought = L["draw"].Truth();
			One.Head = One.Top;
			Out.Ladders.push_back(One);
		}
		for (const LandJson::Json& W : File["ways"].Items)
		{
			Berth B;
			const std::string& From = W["from"].Str();
			B.How = From == "sit" ? Berth::Is::Sits : From == "rail" ? Berth::Is::Rail : From == "door" ? Berth::Is::Below : Berth::Is::Stands;
			B.Post = W["post"].Int(-1);
			B.With = W[B.How == Berth::Is::Below ? "door" : "ring"].Int(-1);
			B.At = PlaceOf(W["at"]);
			B.Facing = W["yaw"].Num() * Degree;
			const LandJson::Json& Way = W["way"];
			for (size_t K = 0; K + 3 < Way.Count(); K += 4)
			{
				Stretch S;
				S.To = PlaceOf(Way, K);
				const int By = Way.At(K + 3).Int();
				S.How = static_cast<Stretch::By>(By % 10);
				if (S.How == Stretch::By::Over) S.Edge = 0.01 * static_cast<double>(By / 10);
				else S.Ladder = By / 10 - 1;
				if (By < 0 || S.Edge > 1.0 || By % 10 > static_cast<int>(Stretch::By::Hands) || (S.How == Stretch::By::Rungs) != (S.Ladder >= 0) || S.Ladder >= static_cast<int>(Out.Ladders.size()))
				{
					OutError = "a way by a ladder she has not";
					return false;
				}
				B.Way.push_back(S);
			}
			if (B.Post < 0 || static_cast<size_t>(B.Post) >= Posts || B.With < 0 || B.Way.empty() || (B.How == Berth::Is::Below && static_cast<size_t>(B.With) >= Out.Doors.size()))
			{
				OutError = "a way to no post of hers";
				return false;
			}
			Out.Berths.push_back(std::move(B));
		}
		// Where each ladder is left: on a deck, wherever one of the ways has him walk on from its head.
		std::vector<uint8_t> Decks(Out.Ladders.size(), 0), Rims(Out.Ladders.size(), 0);
		for (const Berth& B : Out.Berths)
		{
			for (size_t K = 0; K < B.Way.size(); ++K)
			{
				if (B.Way[K].How != Stretch::By::Rungs) continue;
				const size_t L = static_cast<size_t>(B.Way[K].Ladder);
				const double From = K > 0 ? B.Way[K - 1].To.Z : B.At.Z, To = B.Way[K].To.Z;
				const bool bUp = To > From;
				Out.Ladders[L].Head = std::max(From, To);
				// (off it his way goes on across, and then down; onto it he came up, and then across)
				const size_t By = bUp ? K + 2 : K - 2;
				const bool bHands = (bUp || K >= 2) && By < B.Way.size() && B.Way[By].How == Stretch::By::Hands;
				const double Floor = !bHands ? Out.Ladders[L].Head : bUp ? B.Way[By].To.Z : By > 0 ? B.Way[By - 1].To.Z : B.At.Z;
				(Floor < Out.Ladders[L].Head - WallLeast ? Rims : Decks)[L] = 1;
			}
		}
		for (size_t L = 0; L < Decks.size(); ++L)
		{
			Ladder& One = Out.Ladders[L];
			One.bRim = Rims[L] && !Decks[L];
			const auto Hangs = [&One](const Ladder& O) { return std::hypot(O.Foot.X + RungOff * O.OutX - One.Foot.X - RungOff * One.OutX, O.Foot.Y + RungOff * O.OutY - One.Foot.Y - RungOff * One.OutY) < 0.5 && O.Foot.Z < One.Head && One.Foot.Z < O.Head; };
			One.Beside = static_cast<int>(std::find_if(Out.Ladders.begin(), Out.Ladders.end(), Hangs) - Out.Ladders.begin());
		}
		Number(Out, Posts);
		return true;
	}

	void Stations::Keep(const std::vector<uint8_t>& Stays)
	{
		std::vector<int> Now(Stays.size(), -1);
		int Many = 0;
		for (size_t K = 0; K < Stays.size(); ++K)
		{
			if (Stays[K]) Now[K] = Many++;
		}
		std::vector<Berth> Left;
		for (Berth& B : Berths)
		{
			B.Post = Now[static_cast<size_t>(B.Post)];
			if (B.Post >= 0) Left.push_back(std::move(B));
		}
		Berths = std::move(Left);
		Number(*this, static_cast<size_t>(Many));
	}
}
