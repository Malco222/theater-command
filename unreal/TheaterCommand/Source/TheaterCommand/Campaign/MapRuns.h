#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

/**
 * The campaign map's whole-map models drawn only where the eye looks. The thread "Continue cutting waste from the
 * graphics", 26 December 2026, for Brian's "i dont want to compromise the graphics but finding ways to make it run
 * smoother". tc.Speed.MapRuns, 0 as it comes (Campaign/TheaterStillMesh.cpp).
 *
 * What was found. The rivers, the frontiers, the railways, the field works and the buildings are one model each over
 * the whole world, and Unreal leaves out a model only when all of it is out of the picture. So from any height, over
 * any place, the chip is sent every one of them whole: 573,000 triangles of rivers, 429,000 of frontiers, up to 345,000
 * of works, 280,000 of railways, 80,000 to 100,000 of buildings, and some 220,000 again for their twins over the
 * world's seam: 1.6 to 1.9 of the 2.0 to 2.8 million triangles on screen in the Mac's logs of 24 and 25 December.
 *
 * What is done. A model's triangles are kept as they are and in the order they were laid, and that order is cut into
 * runs: a few dozen triangles that follow one another and lie together, with a box round each. A river is laid from
 * its spring to its mouth, a frontier province by province, a railway town by town, so what follows one another lies
 * side by side. Each frame the boxes are held against the picture's edges, and what the chip is given is the stretches
 * of that same list whose boxes touch the picture. Nothing is moved, thinned or laid in another order: what is left out
 * lies outside the picture.
 *
 * What it saves (the laid rivers, railways and frontiers of the whole world in 1943, 946,000 triangles, counted in the
 * cloud over five places): 0 to 2 in a hundred are still sent from a player's usual heights (zoom 0 to 0.45), 2 to 11
 * from zoom 0.6 to 0.75, and 10 to 25 from the very top. It costs up to some 50 draws for 6, and some 10 to 130
 * millionths of a second a frame on a cloud core. What that is in time only the MacBook Air can say.
 *
 * The order. Stretches of a see-through model are drawn in the list's order (Unreal goes by the number each batch is
 * handed over with). Of a solid model's separate draws Unreal leaves the order open; it matters only where two triangles
 * of one model lie at the very same depth, and in all the world's laid rivers there is one such pair that two stretches
 * could part.
 *
 * Plain C++ (no engine): Tools/map_runs/run.sh checks it in the cloud, and the still mesh with it: the same triangles in
 * every picture, whatever the switch.
 */
namespace MapRuns
{
	/** Triangles in a run, at the most: a stretch of river some 16 map units long. */
	constexpr uint32_t Most = 128;
	/** From this many on a run ends where it would stretch over more than Reach. */
	constexpr uint32_t Least = 32;
	/** World units, ten to a map unit. (The picture is some 1,450 of them wide over a province and 23,000 from the top.) */
	constexpr float Reach = 160.0f;
	/** Runs in a block, whose one box is asked first. */
	constexpr uint32_t InBlock = 16;
	/** A gap this small between two stretches is drawn with them: a draw costs more than these few triangles do. */
	constexpr uint32_t Bridge = 256;
	/** Stretches one section is drawn in, at the most. */
	constexpr size_t MostStretches = 24;
	/** A section smaller than this is drawn whole. */
	constexpr uint32_t WorthIt = 2048;

	struct FBounds
	{
		float Min[3] = { 0.0f, 0.0f, 0.0f }, Max[3] = { 0.0f, 0.0f, 0.0f };

		void Take(const FBounds& Other)
		{
			for (int K = 0; K < 3; ++K)
			{
				Min[K] = std::min(Min[K], Other.Min[K]);
				Max[K] = std::max(Max[K], Other.Max[K]);
			}
		}
	};

	/** Triangles First to First + Count of a section's list. */
	struct FStretch
	{
		uint32_t First = 0, Count = 0;
	};

	struct FRun
	{
		FStretch Its;
		FBounds Box;
	};

	/** A section's list as runs, in its own order, and a box round every InBlock of them. Empty where nothing is to be gained. */
	struct FRuns
	{
		std::vector<FRun> Runs;
		std::vector<FBounds> Blocks;
		uint32_t Triangles = 0;

		bool Is() const { return !Runs.empty(); }
	};

	/**
	 * Cuts a list of `Triangles` triangles into runs. `Corners` is the list, three corners a triangle, each the number of a
	 * point; the points' places are three floats each, the first at `Places`, the next `Stride` bytes on. Some 5 ns a
	 * triangle: a frontier that changes hands has its lines laid again on the game's side, and this comes on top.
	 */
	inline FRuns Cut(const uint32_t* Corners, uint32_t Triangles, const void* Places, size_t Stride)
	{
		FRuns Out;
		Out.Triangles = Triangles;
		if (Triangles < WorthIt)
		{
			return Out;
		}
		Out.Runs.reserve(Triangles / Least + 1u);
		const unsigned char* const At = static_cast<const unsigned char*>(Places);
		float Low[3] = {}, High[3] = {};
		uint32_t First = 0, Count = 0;
		auto End = [&]()
		{
			FRun Next;
			Next.Its.First = First;
			Next.Its.Count = Count;
			for (int K = 0; K < 3; ++K)
			{
				Next.Box.Min[K] = Low[K];
				Next.Box.Max[K] = High[K];
			}
			Out.Runs.push_back(Next);
		};
		for (uint32_t Triangle = 0; Triangle < Triangles; ++Triangle, Corners += 3)
		{
			float A[3], B[3], C[3], OwnLow[3], OwnHigh[3];
			std::memcpy(A, At + Corners[0] * Stride, sizeof(A));
			std::memcpy(B, At + Corners[1] * Stride, sizeof(B));
			std::memcpy(C, At + Corners[2] * Stride, sizeof(C));
			for (int K = 0; K < 3; ++K)
			{
				const float Less = A[K] < B[K] ? A[K] : B[K], More = A[K] < B[K] ? B[K] : A[K];
				OwnLow[K] = Less < C[K] ? Less : C[K];
				OwnHigh[K] = More > C[K] ? More : C[K];
			}
			if (Count > 0)
			{
				float BothLow[3], BothHigh[3], Long = 0.0f;
				for (int K = 0; K < 3; ++K)
				{
					BothLow[K] = Low[K] < OwnLow[K] ? Low[K] : OwnLow[K];
					BothHigh[K] = High[K] > OwnHigh[K] ? High[K] : OwnHigh[K];
					const float Side = BothHigh[K] - BothLow[K];
					Long = Long > Side ? Long : Side;
				}
				if (Count < Least || (Count < Most && Long <= Reach))
				{
					for (int K = 0; K < 3; ++K)
					{
						Low[K] = BothLow[K];
						High[K] = BothHigh[K];
					}
					++Count;
					continue;
				}
				End();
			}
			First = Triangle;
			Count = 1;
			for (int K = 0; K < 3; ++K)
			{
				Low[K] = OwnLow[K];
				High[K] = OwnHigh[K];
			}
		}
		End();
		Out.Blocks.reserve(Out.Runs.size() / InBlock + 1u);
		for (size_t Run = 0; Run < Out.Runs.size(); ++Run)
		{
			if (Run % InBlock == 0)
			{
				Out.Blocks.push_back(Out.Runs[Run].Box);
			}
			else
			{
				Out.Blocks.back().Take(Out.Runs[Run].Box);
			}
		}
		return Out;
	}

	/** The stretches of the list to be drawn, in its order: every run whose box `Seen(Box)` says may be in the picture,
	 * and the gaps between them that are not worth a draw of their own. Returns how many triangles they are. */
	template <class TSeen>
	uint32_t Pick(const FRuns& Of, TSeen&& Seen, std::vector<FStretch>& Out)
	{
		Out.clear();
		for (size_t Block = 0; Block < Of.Blocks.size(); ++Block)
		{
			if (!Seen(Of.Blocks[Block]))
			{
				continue;
			}
			const size_t End = std::min(Of.Runs.size(), (Block + 1) * InBlock);
			for (size_t Run = Block * InBlock; Run < End; ++Run)
			{
				const FStretch& Its = Of.Runs[Run].Its;
				if (!Seen(Of.Runs[Run].Box))
				{
					continue;
				}
				if (!Out.empty() && Its.First - (Out.back().First + Out.back().Count) <= Bridge)
				{
					Out.back().Count = Its.First + Its.Count - Out.back().First;
				}
				else
				{
					Out.push_back(Its);
				}
			}
		}
		if (Out.size() > MostStretches)
		{
			// (too many draws: the smallest gaps are drawn through, as many as it takes, the earlier of two alike first)
			std::vector<std::pair<uint32_t, uint32_t>> Gaps;
			Gaps.reserve(Out.size() - 1);
			for (uint32_t Next = 1; Next < Out.size(); ++Next)
			{
				Gaps.emplace_back(Out[Next].First - (Out[Next - 1].First + Out[Next - 1].Count), Next);
			}
			const size_t Closed = Out.size() - MostStretches;
			std::nth_element(Gaps.begin(), Gaps.begin() + static_cast<std::ptrdiff_t>(Closed - 1), Gaps.end());
			const std::pair<uint32_t, uint32_t> Widest = Gaps[Closed - 1];
			size_t Kept = 0;
			for (uint32_t Next = 1; Next < Out.size(); ++Next)
			{
				const std::pair<uint32_t, uint32_t> Gap(Out[Next].First - (Out[Kept].First + Out[Kept].Count), Next);
				if (Gap <= Widest)
				{
					Out[Kept].Count = Out[Next].First + Out[Next].Count - Out[Kept].First;
				}
				else
				{
					Out[++Kept] = Out[Next];
				}
			}
			Out.resize(Kept + 1);
		}
		uint32_t Sum = 0;
		for (const FStretch& Each : Out)
		{
			Sum += Each.Count;
		}
		return Sum;
	}
}
