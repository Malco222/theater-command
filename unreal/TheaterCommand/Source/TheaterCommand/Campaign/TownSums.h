#pragma once

#include "CoreMinimal.h"

/**
 * (Speed, 25 December 2026: tc.Speed.TownsChanged.) A sum of a list's bytes, sixty-four bits wide.
 *
 * Whenever one town of the campaign map changes (its great city gets its civic plots as the first war opens, a yard of the
 * great works is seated beside it, its works are bombed), ACampaignMapActor::BuildTowns raises every town of the map again
 * and lays every square of country they stand in afresh: on the whole world 892 towns in 277 squares, 2.6 million points,
 * each square's near and far model turned into the engine's editing form and then into the chip's, though all but a few
 * squares come out point for point as they stood. With the switch on, the lists a square's mesh is laid from are summed,
 * and a square whose sum is the one its mesh was last laid from is left standing.
 *
 * The sum is Yann Collet's XXH64, written out in TownSums.cpp so that the proof (Tools/towns_changed/run.sh) builds the very
 * lines the game runs: two lists of different bytes have the same sum once in 2^64 times. It is never kept beyond a run
 * of the game, so nothing rests on its byte order.
 */
namespace TownSums
{
	/** The sum of the Bytes bytes at Data, begun from Seed. */
	uint64 Of(const void* Data, uint64 Bytes, uint64 Seed);

	/** A list taken into a running sum: how many it holds, then its bytes. For lists of plain numbers with no gaps between an entry's parts (FVector, FVector2D, FColor, int32). */
	template <typename T>
	void Add(uint64& Sum, const TArray<T>& List)
	{
		const uint64 Count = static_cast<uint64>(List.Num());
		Sum = Of(&Count, sizeof(Count), Sum);
		if (Count > 0)
		{
			Sum = Of(List.GetData(), Count * sizeof(T), Sum);
		}
	}
}
