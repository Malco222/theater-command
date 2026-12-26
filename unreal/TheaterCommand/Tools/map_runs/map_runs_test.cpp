// The cloud test of Campaign/MapRuns.h (tc.Speed.MapRuns; waste, 26 December 2026): the cutting of a whole-map model's
// list into runs, and the picking of the stretches that may be in the picture. No engine. What it holds:
//   a list is cut into runs that follow one another without a gap, none too long, each box round all of its triangles;
//   whatever the list (rivers, frontiers, triangles strewn over the world, some as large as the world) and wherever the
//   map's camera stands, EVERY triangle of which any part is in the picture is in a stretch that is sent, also when the
//   picture is shaken by half a pixel as Unreal shakes it;
//   the stretches come in the list's order, never touch or lie over one another, are never more than the most allowed,
//   and no choice of that few stretches would send fewer triangles;
//   a small list is always sent whole, and a whole list in sight is one stretch.
// And what is gained on a net of rivers as wide as the world, from the heights a player uses.
//
// Usage: Tools/map_runs/run.sh

#include "Campaign/MapRuns.h"
#include "eye.h"

#include <cinttypes>
#include <cstdio>
#include <set>

namespace
{
	int64_t Wrong = 0, Asked = 0;
	void Expect(bool bHolds, const char* What, long long A = 0, long long B = 0)
	{
		++Asked;
		if (!bHolds && ++Wrong <= 20)
		{
			std::printf("WRONG: %s (%lld, %lld)\n", What, A, B);
		}
	}

	struct FDice
	{
		uint64_t State;
		uint64_t Next()
		{
			State ^= State << 13;
			State ^= State >> 7;
			State ^= State << 17;
			return State;
		}
		uint32_t Roll(uint32_t Sides) { return static_cast<uint32_t>((Next() >> 11) % Sides); }
		double Unit() { return static_cast<double>(Next() >> 11) / 9007199254740992.0; }
	};

	/** A point as the still mesh hands it over: its place first, other things after it. */
	struct FPoint
	{
		float Place[3];
		float Rest[4];
	};
	struct FList
	{
		std::vector<FPoint> Points;
		std::vector<uint32_t> Corners;
		uint32_t Triangles() const { return static_cast<uint32_t>(Corners.size() / 3); }
		uint32_t Add(double X, double Y, double Z)
		{
			Points.push_back({ { static_cast<float>(X), static_cast<float>(Y), static_cast<float>(Z) }, { 7.0f, 7.0f, 7.0f, 7.0f } });
			return static_cast<uint32_t>(Points.size() - 1);
		}
		void Triangle(uint32_t A, uint32_t B, uint32_t C)
		{
			Corners.push_back(A);
			Corners.push_back(B);
			Corners.push_back(C);
		}
	};
	constexpr double North = 17000.0, East = 76000.0; // (the whole world in the game's measure)

	/** Bands that wander over the world, as the rivers and the frontiers are laid: anywhere, or land by land, as the
	 * game's own lists go (Lands: so many side by side). */
	void Wander(FList& To, FDice& Dice, int Bands, int Steps, double Step, double Wide, int Lands = 0)
	{
		for (int Band = 0; Band < Bands; ++Band)
		{
			double X = (Dice.Unit() - 0.5) * North, Y = (Dice.Unit() - 0.5) * East, Way = Dice.Unit() * 6.28;
			if (Lands > 0)
			{
				Y = ((Band * Lands / Bands + Dice.Unit()) / Lands - 0.5) * East;
			}
			uint32_t Left = 0, Right = 0;
			for (int At = 0; At <= Steps; ++At)
			{
				const double Z = Dice.Unit() * 60.0;
				const uint32_t NewLeft = To.Add(X - std::sin(Way) * Wide, Y + std::cos(Way) * Wide, Z), NewRight = To.Add(X + std::sin(Way) * Wide, Y - std::cos(Way) * Wide, Z);
				if (At > 0)
				{
					To.Triangle(Left, NewLeft, Right);
					To.Triangle(Right, NewLeft, NewRight);
				}
				Left = NewLeft;
				Right = NewRight;
				Way += (Dice.Unit() - 0.5) * 0.9;
				X += std::cos(Way) * Step;
				Y += std::sin(Way) * Step;
			}
		}
	}
	/** Triangles anywhere, of any size up to Large. */
	void Strew(FList& To, FDice& Dice, int Count, double Large)
	{
		for (int At = 0; At < Count; ++At)
		{
			const double X = (Dice.Unit() - 0.5) * North, Y = (Dice.Unit() - 0.5) * East, Size = Dice.Unit() * Large;
			const auto Off = [&Dice, Size]() { return (Dice.Unit() - 0.5) * Size; };
			const double AX = Off(), AY = Off(), BX = Off(), BY = Off();
			const uint32_t A = To.Add(X, Y, Dice.Unit() * 60.0), B = To.Add(X + AX, Y + AY, Dice.Unit() * 60.0), C = To.Add(X + BX, Y + BY, Dice.Unit() * 60.0);
			To.Triangle(A, B, C);
		}
	}

	MapRuns::FRuns CutOf(const FList& List)
	{
		return MapRuns::Cut(List.Corners.data(), List.Triangles(), &List.Points.data()->Place, sizeof(FPoint));
	}

	void HoldsTogether(const FList& List, const MapRuns::FRuns& Runs)
	{
		Expect(Runs.Triangles == List.Triangles(), "the runs are of another list");
		if (List.Triangles() < MapRuns::WorthIt)
		{
			Expect(!Runs.Is(), "a small list is cut");
			return;
		}
		uint32_t Next = 0;
		for (size_t Run = 0; Run < Runs.Runs.size(); ++Run)
		{
			const MapRuns::FRun& Its = Runs.Runs[Run];
			Expect(Its.Its.First == Next && Its.Its.Count > 0, "a run does not begin where the last one ended", Its.Its.First, Next);
			Expect(Its.Its.Count <= MapRuns::Most && (Its.Its.Count >= MapRuns::Least || Run + 1 == Runs.Runs.size()), "a run too long or too short", Its.Its.Count);
			Next += Its.Its.Count;
			bool bIn = true, bInBlock = true;
			const MapRuns::FBounds& Block = Runs.Blocks[Run / MapRuns::InBlock];
			for (uint32_t Corner = Its.Its.First * 3; Corner < Next * 3; ++Corner)
			{
				const FPoint& Point = List.Points[List.Corners[Corner]];
				for (int K = 0; K < 3; ++K)
				{
					bIn = bIn && Point.Place[K] >= Its.Box.Min[K] && Point.Place[K] <= Its.Box.Max[K];
					bInBlock = bInBlock && Point.Place[K] >= Block.Min[K] && Point.Place[K] <= Block.Max[K];
				}
			}
			Expect(bIn, "a triangle outside its run's box", static_cast<long long>(Run));
			Expect(bInBlock, "a triangle outside its block's box", static_cast<long long>(Run));
		}
		Expect(Next == List.Triangles(), "the runs are not the whole list", Next, List.Triangles());
		Expect(Runs.Blocks.size() == (Runs.Runs.size() + MapRuns::InBlock - 1) / MapRuns::InBlock, "another number of blocks");
	}

	/** The question the still mesh's proxy asks of a box (TheaterStillMesh.cpp, GetDynamicMeshElements). */
	bool Seen(const MapEye::FEye& Eye, const MapRuns::FBounds& Box)
	{
		const MapEye::FSpot Middle{ 0.5 * (Box.Min[0] + Box.Max[0]), 0.5 * (Box.Min[1] + Box.Max[1]), 0.5 * (Box.Min[2] + Box.Max[2]) };
		const MapEye::FSpot Away = Middle - Eye.At;
		const double Room = 0.1 + 0.002 * std::sqrt(MapEye::Dot(Away, Away));
		return MapEye::BoxMayTouch(Eye, Middle, { 0.5 * (Box.Max[0] - Box.Min[0]) + Room, 0.5 * (Box.Max[1] - Box.Min[1]) + Room, 0.5 * (Box.Max[2] - Box.Min[2]) + Room });
	}

	struct FGain
	{
		double Sent = 0.0, InSight = 0.0;
		int Draws = 0;
	};
	FGain Look(const FList& List, const MapRuns::FRuns& Runs, FDice& Dice, double X, double Y, double Zoom, double Heading)
	{
		const MapEye::FEye Eye = MapEye::Over(X, Y, Zoom, Heading);
		// (half a pixel of a picture 756 dots wide: the game's own at half its size, the coarsest it draws)
		const double Aside = Dice.Roll(2) ? 1.0 : -1.0, Upward = Dice.Roll(2) ? 1.0 : -1.0;
		const MapEye::FEye Shaken = MapEye::Over(X, Y, Zoom, Heading, Aside / 756.0, Upward / 491.0);
		std::vector<MapRuns::FStretch> Out(3); // (what was in it before must not matter)
		const uint32_t Sent = MapRuns::Pick(Runs, [&Eye](const MapRuns::FBounds& Box) { return Seen(Eye, Box); }, Out);
		std::vector<uint8_t> In(List.Triangles(), 0);
		uint32_t Sum = 0, Past = 0;
		for (size_t At = 0; At < Out.size(); ++At)
		{
			Expect(Out[At].Count > 0 && Out[At].First + Out[At].Count <= List.Triangles(), "a stretch that is empty or runs past the list", Out[At].First, Out[At].Count);
			Expect(At == 0 || Out[At].First > Past + MapRuns::Bridge, "two stretches that lie over one another, or so near that they are one", Out[At].First, Past);
			Past = Out[At].First + Out[At].Count;
			Sum += Out[At].Count;
			std::fill(In.begin() + Out[At].First, In.begin() + Past, static_cast<uint8_t>(1));
		}
		Expect(Out.size() <= MapRuns::MostStretches, "too many stretches", static_cast<long long>(Out.size()));
		Expect(Sum == Sent, "the number of triangles told is not what is sent", Sum, Sent);
		uint32_t InSight = 0, Lost = 0;
		for (uint32_t Triangle = 0; Triangle < List.Triangles(); ++Triangle)
		{
			MapEye::FSpot Corner[3];
			for (int K = 0; K < 3; ++K)
			{
				const FPoint& Point = List.Points[List.Corners[Triangle * 3 + static_cast<uint32_t>(K)]];
				Corner[K] = { Point.Place[0], Point.Place[1], Point.Place[2] };
			}
			const bool bInSight = MapEye::Touches(Eye, Corner[0], Corner[1], Corner[2]);
			InSight += bInSight ? 1 : 0;
			if (!In[Triangle] && (bInSight || MapEye::Touches(Shaken, Corner[0], Corner[1], Corner[2])))
			{
				++Lost;
			}
		}
		Expect(Lost == 0, "a triangle in the picture is not sent", Lost, InSight);

		// The fewest triangles that so few stretches can be: the runs in sight, and the smallest gaps between them.
		std::vector<uint32_t> Gaps;
		uint32_t Runs_ = 0, Last = 0;
		bool bAny = false;
		for (size_t Run = 0; Run < Runs.Runs.size(); ++Run)
		{
			if (!Seen(Eye, Runs.Runs[Run].Box))
			{
				continue;
			}
			const MapRuns::FStretch& Its = Runs.Runs[Run].Its;
			if (bAny && Its.First - Last > MapRuns::Bridge)
			{
				Gaps.push_back(Its.First - Last);
			}
			else if (bAny)
			{
				Runs_ += Its.First - Last;
			}
			Runs_ += Its.Count;
			Last = Its.First + Its.Count;
			bAny = true;
		}
		std::sort(Gaps.begin(), Gaps.end());
		const size_t Stretches = bAny ? Gaps.size() + 1 : 0;
		for (size_t At = 0; At + MapRuns::MostStretches < Stretches; ++At)
		{
			Runs_ += Gaps[At];
		}
		Expect(Runs_ == Sent, "fewer triangles would have done", Sent, Runs_);
		Expect(Out.size() == std::min(Stretches, MapRuns::MostStretches), "another number of stretches than it needs", static_cast<long long>(Out.size()), static_cast<long long>(Stretches));
		return { static_cast<double>(Sent) / List.Triangles(), static_cast<double>(InSight) / List.Triangles(), static_cast<int>(Out.size()) };
	}
}

int main()
{
	FDice Dice{ 0x6d61707275e7ull };

	// Lists of every kind, looked at from everywhere.
	int Lists = 0;
	for (int Kind = 0; Kind < 40; ++Kind)
	{
		FList List;
		switch (Kind % 5)
		{
		case 0: Wander(List, Dice, 12 + static_cast<int>(Dice.Roll(30)), 200, 9.0, 2.0); break;
		case 1: Wander(List, Dice, 200, 5 + static_cast<int>(Dice.Roll(40)), 40.0, 3.0); break;
		case 2: Strew(List, Dice, 1500 + static_cast<int>(Dice.Roll(4000)), 60.0); break;
		case 3: Strew(List, Dice, 2048 + static_cast<int>(Dice.Roll(2)) - 1, 30000.0); break;
		default:
			// (a net of rivers with a few triangles as large as the world among it, and three points on one spot)
			Wander(List, Dice, 20, 120, 9.0, 2.0);
			Strew(List, Dice, 5, 40000.0);
			List.Triangle(0, 0, 0);
			Wander(List, Dice, 20, 120, 9.0, 2.0);
			break;
		}
		const MapRuns::FRuns Runs = CutOf(List);
		HoldsTogether(List, Runs);
		++Lists;
		for (int View = 0; View < 24 && Runs.Is(); ++View)
		{
			const double X = (Dice.Unit() - 0.5) * North * 1.2, Y = (Dice.Unit() - 0.5) * East * 1.2, Zoom = Dice.Unit();
			Look(List, Runs, Dice, X, Y, Zoom, Dice.Roll(3) == 0 ? Dice.Unit() * 6.28 : 0.0);
		}
		std::vector<MapRuns::FStretch> All;
		if (Runs.Is())
		{
			Expect(MapRuns::Pick(Runs, [](const MapRuns::FBounds&) { return true; }, All) == List.Triangles() && All.size() == 1 && All[0].First == 0, "a list all in sight is not one stretch");
			Expect(MapRuns::Pick(Runs, [](const MapRuns::FBounds&) { return false; }, All) == 0 && All.empty(), "a list all out of sight is sent");
		}
	}
	{
		const FList None;
		Expect(!MapRuns::Cut(nullptr, 0, nullptr, sizeof(FPoint)).Is(), "an empty list is cut");
		Expect(None.Triangles() == 0, "an empty list");
	}
	std::printf("%d lists cut and looked at from 24 places each: every triangle in the picture is sent, in order, in as few triangles as can be\n", Lists);

	// The net of rivers of a whole world, from the heights a player uses.
	FList World;
	Wander(World, Dice, 840, 250, 9.0, 2.0, 60);
	const MapRuns::FRuns Runs = CutOf(World);
	HoldsTogether(World, Runs);
	std::printf("a net of %u triangles in %zu runs:\n", World.Triangles(), Runs.Runs.size());
	for (const double Zoom : { 0.0, 0.25, 0.45, 0.75, 1.0 })
	{
		FGain Sum;
		constexpr int Places = 5;
		for (int Place = 0; Place < Places; ++Place)
		{
			const double X = (Dice.Unit() - 0.5) * North * 0.5, Y = (Dice.Unit() - 0.5) * East * 0.5;
			const FGain One = Look(World, Runs, Dice, X, Y, Zoom, 0.0);
			Sum.Sent += One.Sent / Places;
			Sum.InSight += One.InSight / Places;
			Sum.Draws = std::max(Sum.Draws, One.Draws);
		}
		std::printf("  zoom %.2f: %5.1f in a hundred sent, %5.1f in the picture, in at most %d draws\n", Zoom, 100.0 * Sum.Sent, 100.0 * Sum.InSight, Sum.Draws);
		Expect(Zoom > 0.5 || Sum.Sent < 0.05, "too much is sent from a player's usual heights", static_cast<long long>(1000.0 * Sum.Sent));
	}
	std::printf("%lld checks, %lld failed\n", static_cast<long long>(Asked), static_cast<long long>(Wrong));
	return Wrong == 0 ? 0 : 1;
}
