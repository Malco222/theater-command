#include "Battle/ShipOpenings.h"

#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace ShipOpenings
{
	namespace
	{
		constexpr int OpeningKinds = 7; // (the file's: a hole is none of hers)
		constexpr const char* OpeningNames[] = { "window", "door", "casemate", "shutter", "hangar_end", "lift", "hatch", "hole" };

		/** How readily smoke takes a way out: what is wide open and leads into a large room before a small pane. */
		double OpeningPull(const Opening& One)
		{
			switch (One.What)
			{
			case Kind::Lift: return 2.6;
			case Kind::HangarEnd: return 2.4;
			case Kind::Shutter: return One.Wide > 2.5 ? 1.7 : 1.25;
			case Kind::Casemate: return 1.5;
			case Kind::Door: return 1.3;
			case Kind::Hatch: return 0.9;
			case Kind::Window: return One.Wide > 0.55 ? 0.95 : 0.7;
			default: return 1.0;
			}
		}

		/** How far from the hole a blow fills her with smoke (metres), and out of how many openings it is seen to come. */
		struct OpeningReach
		{
			double Metres = 0.0;
			int Most = 0;
		};
		OpeningReach ReachOf(const std::string& Row)
		{
			return Row == "torpedo" ? OpeningReach{ 24.0, 6 } : Row == "bomb500" ? OpeningReach{ 19.0, 6 } : Row == "bomb250" ? OpeningReach{ 14.0, 5 }
				: Row == "how150" ? OpeningReach{ 9.0, 3 } : Row == "how105" ? OpeningReach{ 5.5, 2 } : OpeningReach{};
		}
		/** The torn hole's own breadth, as Battle/ShipScarCore paints it. */
		double HoleOf(const std::string& Row)
		{
			return Row == "bomb500" ? 4.8 : Row == "bomb250" ? 3.6 : Row == "how150" ? 2.0 : 1.2;
		}

		/** Numbers from 0 to 1 that hang on the hit and the opening alone. */
		double OpeningDice(uint32_t Seed, size_t Which, uint32_t Salt)
		{
			uint64_t Mix = (static_cast<uint64_t>(Seed) + 1u) * 0x9E3779B97F4A7C15ull ^ (static_cast<uint64_t>(Which) + 1u) * 0xBF58476D1CE4E5B9ull ^ (static_cast<uint64_t>(Salt) + 1u) * 0x94D049BB133111EBull;
			Mix ^= Mix >> 30;
			Mix *= 0xBF58476D1CE4E5B9ull;
			Mix ^= Mix >> 27;
			Mix *= 0x94D049BB133111EBull;
			Mix ^= Mix >> 31;
			return static_cast<double>(Mix >> 11) * (1.0 / 9007199254740992.0);
		}

		double OpeningsApart(const Opening& A, const Opening& B)
		{
			return std::hypot(A.X - B.X, A.Y - B.Y, A.Z - B.Z);
		}

		/** Room between two that smoke, so that each is seen for itself. */
		double OpeningRoom(const Opening& A, const Opening& B)
		{
			return 1.6 + 0.35 * std::min(std::max(A.Wide, A.High) + std::max(B.Wide, B.High), 14.0);
		}
	}

	const char* NameOf(Kind What)
	{
		return OpeningNames[std::min<size_t>(static_cast<size_t>(What), static_cast<size_t>(OpeningKinds))];
	}

	bool Table::Read(const std::string& Json, std::string& OutError)
	{
		LandJson::Json Whole;
		if (!LandJson::Parse(Json, Whole, OutError))
		{
			return false;
		}
		const LandJson::Json& Names = Whole["kinds"];
		std::vector<Kind> Kinds;
		for (size_t K = 0; K < Names.Count(); ++K)
		{
			const auto Is = std::find_if(OpeningNames, OpeningNames + OpeningKinds, [&](const char* Name) { return Names.At(K).Str() == Name; });
			if (Is == OpeningNames + OpeningKinds)
			{
				OutError = "a kind of opening this game does not know: " + Names.At(K).Str();
				return false;
			}
			Kinds.push_back(static_cast<Kind>(Is - OpeningNames));
		}
		const LandJson::Json& Hers = Whole["ships"];
		if (!Hers.IsObject() || Hers.Count() == 0)
		{
			OutError = "no ships in it";
			return false;
		}
		std::vector<std::pair<std::string, std::vector<Opening>>> Read;
		for (size_t S = 0; S < Hers.Count(); ++S)
		{
			std::vector<Opening> All;
			for (const LandJson::Json& Line : Hers.Values[S].Items)
			{
				const int What = Line.At(0).Int(-1);
				if (Line.Count() != 9 || What < 0 || What >= static_cast<int>(Kinds.size()))
				{
					OutError = Hers.Keys[S] + ": a line that is no opening";
					return false;
				}
				Opening One;
				One.What = Kinds[static_cast<size_t>(What)];
				One.X = 0.01 * Line.At(1).Num();
				One.Y = 0.01 * Line.At(2).Num();
				One.Z = 0.01 * Line.At(3).Num();
				const double Turn = Line.At(4).Num();
				if (Turn < 900.0)
				{
					One.WayX = std::cos(Turn * 0.017453292519943295);
					One.WayY = std::sin(Turn * 0.017453292519943295);
					One.WayZ = 0.0;
				}
				One.Wide = 0.01 * Line.At(5).Num();
				One.High = 0.01 * Line.At(6).Num();
				One.Over = 0.01 * Line.At(7).Num();
				One.Out = 0.01 * Line.At(8).Num();
				All.push_back(One);
			}
			Read.emplace_back(Hers.Keys[S], std::move(All));
		}
		std::sort(Read.begin(), Read.end(), [](const auto& A, const auto& B) { return A.first < B.first; });
		Ships = std::move(Read);
		return true;
	}

	const std::vector<Opening>* Table::Of(const std::string& Ship) const
	{
		const auto Found = std::lower_bound(Ships.begin(), Ships.end(), Ship, [](const auto& One, const std::string& Name) { return One.first < Name; });
		return Found != Ships.end() && Found->first == Ship ? &Found->second : nullptr;
	}

	std::vector<Opening> Table::Struck(const std::string& Ship, const Blow& By) const
	{
		std::vector<Opening> Out;
		const OpeningReach Far = ReachOf(By.Row);
		if (Far.Most <= 0 || !(std::isfinite(By.X) && std::isfinite(By.Y) && std::isfinite(By.Z)))
		{
			return Out;
		}
		const bool bTorpedo = By.Row == "torpedo";
		Opening Hole;
		Hole.X = By.X;
		Hole.Y = By.Y;
		Hole.Z = By.Z;
		const double Length = std::hypot(By.WayX, By.WayY, By.WayZ);
		if (Length > 1.0e-6)
		{
			Hole.WayX = By.WayX / Length;
			Hole.WayY = By.WayY / Length;
			Hole.WayZ = By.WayZ / Length;
		}
		Hole.Wide = Hole.High = HoleOf(By.Row);
		if (!bTorpedo)
		{
			Out.push_back(Hole);
		}
		const std::vector<Opening>* Hers = Of(Ship);
		if (!Hers)
		{
			return Out;
		}
		// How far the smoke has to come: along her decks it goes easily, from one deck to another less so, and up sooner than
		// down. A hit on one side is not seen out of the other.
		const bool bSide = bTorpedo || std::fabs(Hole.WayY) > 0.5;
		struct Way
		{
			size_t Which = 0;
			double Comes = 0.0, Counts = 0.0;
		};
		std::vector<Way> Ways;
		for (size_t K = 0; K < Hers->size(); ++K)
		{
			const Opening& One = (*Hers)[K];
			if (bSide && One.Y * Hole.Y < 0.0 && std::fabs(One.Y) > 2.0)
			{
				continue;
			}
			const double Up = One.Z - Hole.Z, Pull = OpeningPull(One);
			const bool bRoom = One.What == Kind::Lift || One.What == Kind::HangarEnd || (One.What == Kind::Shutter && One.Wide > 2.5);
			// (to a level one's nearest edge: a lift is a room wide)
			const double Edge = One.WayZ > 0.5 || One.What == Kind::HangarEnd ? 0.5 * std::max(One.Wide, One.High) : 0.0;
			const double Comes = std::max(0.0, std::hypot((One.X - Hole.X) / 1.35, 0.55 * (One.Y - Hole.Y), (Up > 0.0 && !bTorpedo ? 1.1 : bTorpedo ? 0.7 : 1.3) * Up) - Edge);
			// (a hangar is one room from end to end)
			if (Comes > Far.Metres * (bRoom && Far.Metres > 12.0 ? 2.6 : 1.0) || OpeningsApart(One, Hole) < 0.5 * Hole.Wide)
			{
				continue;
			}
			Ways.push_back({ K, Comes, (Comes + 2.0) / Pull * (0.75 + 0.5 * OpeningDice(By.Seed, K, 1)) });
		}
		std::sort(Ways.begin(), Ways.end(), [](const Way& A, const Way& B) { return A.Counts != B.Counts ? A.Counts < B.Counts : A.Which < B.Which; });
		const size_t First = Out.size();
		int Panes = 0;
		for (const Way& One : Ways)
		{
			if (static_cast<int>(Out.size() - First) >= Far.Most)
			{
				break;
			}
			Opening Takes = (*Hers)[One.Which];
			if ((Takes.What == Kind::Window && Panes >= (Far.Most + 1) / 2)
				|| std::any_of(Out.begin() + static_cast<std::ptrdiff_t>(First), Out.end(), [&](const Opening& Has) { return OpeningsApart(Has, Takes) < OpeningRoom(Has, Takes); }))
			{
				continue;
			}
			Panes += Takes.What == Kind::Window ? 1 : 0;
			Takes.After = 0.5 + One.Comes / 4.5 * (0.7 + 0.6 * OpeningDice(By.Seed, One.Which, 2));
			Takes.Share = std::clamp((1.05 - 0.75 * One.Comes / Far.Metres) * (0.85 + 0.3 * OpeningDice(By.Seed, One.Which, 3)), 0.25, 1.0);
			Out.push_back(Takes);
		}
		std::sort(Out.begin() + static_cast<std::ptrdiff_t>(First), Out.end(), [](const Opening& A, const Opening& B) { return A.After < B.After; });
		return Out;
	}

	std::vector<Opening> Table::Along(const std::string& Ship, double FromX, double ToX, uint32_t Seed) const
	{
		std::vector<Opening> Out;
		const std::vector<Opening>* Hers = Of(Ship);
		if (!Hers)
		{
			return Out;
		}
		std::vector<std::pair<double, size_t>> Tells;
		for (size_t K = 0; K < Hers->size(); ++K)
		{
			const Opening& One = (*Hers)[K];
			if (One.X >= std::min(FromX, ToX) && One.X <= std::max(FromX, ToX))
			{
				Tells.emplace_back(-OpeningPull(One) * (0.8 + 0.4 * OpeningDice(Seed, K, 4)), K);
			}
		}
		std::sort(Tells.begin(), Tells.end());
		// (the first ones are spread over the whole stretch: the room between two shrinks as she fills)
		std::vector<bool> bTaken(Tells.size(), false);
		for (const double Room : { 12.0, 7.0, 4.0, 0.0 })
		{
			for (size_t K = 0; K < Tells.size(); ++K)
			{
				Opening One = (*Hers)[Tells[K].second];
				if (bTaken[K] || std::any_of(Out.begin(), Out.end(), [&](const Opening& Has) { return OpeningsApart(Has, One) < std::max(Room, OpeningRoom(Has, One)); }))
				{
					continue;
				}
				bTaken[K] = true;
				One.Share = 0.65 + 0.35 * OpeningDice(Seed, Tells[K].second, 5);
				Out.push_back(One);
			}
		}
		return Out;
	}
}
