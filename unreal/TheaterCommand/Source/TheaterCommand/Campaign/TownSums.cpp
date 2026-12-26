#include "Campaign/TownSums.h"

// (Speed, 25 December 2026: tc.Speed.TownsChanged.) XXH64: four running words take thirty-two bytes a round, and what is left
// at the end is folded in eight, four and one byte at a time. See TownSums.h for what it is for.
namespace
{
	const uint64 Prime1 = 0x9E3779B185EBCA87ull, Prime2 = 0xC2B2AE3D27D4EB4Full, Prime3 = 0x165667B19E3779F9ull;
	const uint64 Prime4 = 0x85EBCA77C2B2AE63ull, Prime5 = 0x27D4EB2F165667C5ull;

	FORCEINLINE uint64 Turned(uint64 Word, int32 By)
	{
		return (Word << By) | (Word >> (64 - By));
	}

	FORCEINLINE uint64 Word64(const uint8* At)
	{
		uint64 Word;
		FMemory::Memcpy(&Word, At, sizeof(Word));
		return Word;
	}

	FORCEINLINE uint64 Round(uint64 Running, uint64 Word)
	{
		return Turned(Running + Word * Prime2, 31) * Prime1;
	}

	FORCEINLINE uint64 Merged(uint64 Sum, uint64 Running)
	{
		return (Sum ^ Round(0, Running)) * Prime1 + Prime4;
	}
}

uint64 TownSums::Of(const void* Data, uint64 Bytes, uint64 Seed)
{
	const uint8* At = static_cast<const uint8*>(Data);
	const uint8* const End = At + Bytes;
	uint64 Sum;
	if (Bytes >= 32)
	{
		uint64 A = Seed + Prime1 + Prime2, B = Seed + Prime2, C = Seed, D = Seed - Prime1;
		for (const uint8* const Last = End - 32; At <= Last; At += 32)
		{
			A = Round(A, Word64(At));
			B = Round(B, Word64(At + 8));
			C = Round(C, Word64(At + 16));
			D = Round(D, Word64(At + 24));
		}
		Sum = Turned(A, 1) + Turned(B, 7) + Turned(C, 12) + Turned(D, 18);
		Sum = Merged(Merged(Merged(Merged(Sum, A), B), C), D);
	}
	else
	{
		Sum = Seed + Prime5;
	}
	Sum += Bytes;
	for (; At + 8 <= End; At += 8)
	{
		Sum = Turned(Sum ^ Round(0, Word64(At)), 27) * Prime1 + Prime4;
	}
	if (At + 4 <= End)
	{
		uint32 Half;
		FMemory::Memcpy(&Half, At, sizeof(Half));
		Sum = Turned(Sum ^ (static_cast<uint64>(Half) * Prime1), 23) * Prime2 + Prime3;
		At += 4;
	}
	for (; At < End; ++At)
	{
		Sum = Turned(Sum ^ (static_cast<uint64>(*At) * Prime5), 11) * Prime1;
	}
	Sum ^= Sum >> 33;
	Sum *= Prime2;
	Sum ^= Sum >> 29;
	Sum *= Prime3;
	Sum ^= Sum >> 32;
	return Sum;
}
