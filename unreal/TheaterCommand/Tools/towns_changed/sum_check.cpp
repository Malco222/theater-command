// The sum tc.Speed.TownsChanged rests on (Campaign/TownSums.cpp), held to what it says it is: XXH64. The answers below are
// those of the reference library (python's xxhash 4.1.0, 25 December 2026) for the bytes (i * 131 + 7) & 255, at lengths
// that reach every branch (none, under a word, under a round, whole rounds and what is left over), each from three seeds.
// Then what the towns need of it: the same answer wherever in memory the bytes lie, another for any one bit turned, and
// lists that part at another place summed differently.   sum_check [how many MB to time]
#include "CoreMinimal.h"
#include "Campaign/TownSums.h"

#include <cstdio>
#include <set>
#include <vector>

int main(int argc, char** argv)
{
	struct FKnown { int32 Bytes; uint64 Seed, Sum; };
	static const FKnown Known[] = {
	{ 0, 0x0000000000000000ull, 0xEF46DB3751D8E999ull }, { 0, 0x0000000000000001ull, 0xD5AFBA1336A3BE4Bull }, { 0, 0x9E3779B97F4A7C15ull, 0xC4349FC93C010000ull },
	{ 1, 0x0000000000000000ull, 0xA96C7F0CE858BBB7ull }, { 1, 0x0000000000000001ull, 0x0766883A0A47A96Aull }, { 1, 0x9E3779B97F4A7C15ull, 0x585882422A6165E7ull },
	{ 3, 0x0000000000000000ull, 0xBED43740EE6332BBull }, { 3, 0x0000000000000001ull, 0x95BA63F005E6E6CAull }, { 3, 0x9E3779B97F4A7C15ull, 0x45FA1406538FA168ull },
	{ 4, 0x0000000000000000ull, 0xFA212AE44B3BB23Dull }, { 4, 0x0000000000000001ull, 0x319607B5CA9D59D4ull }, { 4, 0x9E3779B97F4A7C15ull, 0xA65107F22943365Aull },
	{ 7, 0x0000000000000000ull, 0x2744460DD675D2C0ull }, { 7, 0x0000000000000001ull, 0x0047CDCE49D4BC99ull }, { 7, 0x9E3779B97F4A7C15ull, 0xC9B637E2C4599DE2ull },
	{ 8, 0x0000000000000000ull, 0x994B676B71CE94DDull }, { 8, 0x0000000000000001ull, 0xC14D78E582FE5026ull }, { 8, 0x9E3779B97F4A7C15ull, 0xCE592D5F53E192ECull },
	{ 15, 0x0000000000000000ull, 0x09E6451ED2FF8B1Dull }, { 15, 0x0000000000000001ull, 0x40A4206CC723CCE4ull }, { 15, 0x9E3779B97F4A7C15ull, 0x47A857D1F90C35E1ull },
	{ 16, 0x0000000000000000ull, 0x94AD0095E72B24D5ull }, { 16, 0x0000000000000001ull, 0x0C9B8F12F2AE6C76ull }, { 16, 0x9E3779B97F4A7C15ull, 0x3F8FEA7C86A04013ull },
	{ 31, 0x0000000000000000ull, 0x6711D55E306B5D8Full }, { 31, 0x0000000000000001ull, 0xE811D10B03941E82ull }, { 31, 0x9E3779B97F4A7C15ull, 0x24C4E99AB0404B5Eull },
	{ 32, 0x0000000000000000ull, 0x07F7B8E3BC5D6E25ull }, { 32, 0x0000000000000001ull, 0xDF4F0F6EA84EBBCAull }, { 32, 0x9E3779B97F4A7C15ull, 0x046E99BBDA1A814Bull },
	{ 33, 0x0000000000000000ull, 0x09F85EEB4E1CBE9Full }, { 33, 0x0000000000000001ull, 0x489F1772049E476Cull }, { 33, 0x9E3779B97F4A7C15ull, 0xD7FE2BFEE6E4CDEDull },
	{ 63, 0x0000000000000000ull, 0xB7C9968C066CB6A5ull }, { 63, 0x0000000000000001ull, 0xBE65BC64322F219Bull }, { 63, 0x9E3779B97F4A7C15ull, 0xBD457F9EA47180C8ull },
	{ 64, 0x0000000000000000ull, 0x50D4159A0411632Eull }, { 64, 0x0000000000000001ull, 0x8EA281CE694F574Dull }, { 64, 0x9E3779B97F4A7C15ull, 0xA768F350A8E4FCF6ull },
	{ 65, 0x0000000000000000ull, 0xD277176BFF863EFCull }, { 65, 0x0000000000000001ull, 0x1B26DDAA63626478ull }, { 65, 0x9E3779B97F4A7C15ull, 0xFE99AB21E40D4B0Cull },
	{ 100, 0x0000000000000000ull, 0x9DDADA11D3DC2D8Full }, { 100, 0x0000000000000001ull, 0xE6A0D25E6E0A7F2Aull }, { 100, 0x9E3779B97F4A7C15ull, 0x35546BD9A4779AE4ull },
	{ 1000, 0x0000000000000000ull, 0x0BF0BDBCC82EB373ull }, { 1000, 0x0000000000000001ull, 0x82F34486D530BE54ull }, { 1000, 0x9E3779B97F4A7C15ull, 0x3ECB5D7B5E7C64CFull },
	{ 4099, 0x0000000000000000ull, 0xC2C15A86D6A1985Bull }, { 4099, 0x0000000000000001ull, 0xBF6F99EC6217F953ull }, { 4099, 0x9E3779B97F4A7C15ull, 0x5510E3B748C0963Aull },
	};
	int Faults = 0, Held = 0;
	std::vector<uint8> Bytes(4099 + 16);
	for (const FKnown& Each : Known)
	{
		// (at every place a word can begin: the sum reads its bytes wherever they lie)
		for (int32 Off = 0; Off < 8; ++Off)
		{
			for (int32 K = 0; K < Each.Bytes; ++K) { Bytes[Off + K] = static_cast<uint8>((K * 131 + 7) & 255); }
			const uint64 Sum = TownSums::Of(Bytes.data() + Off, Each.Bytes, Each.Seed);
			++Held;
			if (Sum != Each.Sum) { ++Faults; printf("FAULT: %d bytes from seed %016llx at offset %d: %016llx, not %016llx\n", Each.Bytes, (unsigned long long)Each.Seed, Off, (unsigned long long)Sum, (unsigned long long)Each.Sum); }
		}
	}
	// (any one bit turned, at four lengths: another sum, and no two of them alike)
	for (const int32 Long : { 5, 31, 257, 1031 })
	{
		for (int32 K = 0; K < Long; ++K) { Bytes[K] = static_cast<uint8>((K * 131 + 7) & 255); }
		std::set<uint64> Seen = { TownSums::Of(Bytes.data(), Long, 0) };
		for (int32 Bit = 0; Bit < Long * 8; ++Bit)
		{
			Bytes[Bit / 8] ^= static_cast<uint8>(1 << (Bit % 8));
			Seen.insert(TownSums::Of(Bytes.data(), Long, 0));
			Bytes[Bit / 8] ^= static_cast<uint8>(1 << (Bit % 8));
		}
		++Held;
		if (static_cast<int32>(Seen.size()) != Long * 8 + 1) { ++Faults; printf("FAULT: %d bytes: %d sums of %d were alike\n", Long, Long * 8 + 1 - static_cast<int32>(Seen.size()), Long * 8 + 1); }
	}
	// (lists: the same numbers parted at another place, an empty list more, and the order of two lists, all tell)
	{
		auto Of = [](std::initializer_list<std::initializer_list<int32>> Lists) { uint64 Sum = 0; for (const std::initializer_list<int32>& Each : Lists) { TArray<int32> List; for (const int32 N : Each) { List.Add(N); } TownSums::Add(Sum, List); } return Sum; };
		const std::set<uint64> Seen = { Of({ { 1, 2 }, { 3 } }), Of({ { 1 }, { 2, 3 } }), Of({ { 1, 2, 3 } }), Of({ { 1, 2, 3 }, {} }), Of({ {}, { 1, 2, 3 } }), Of({ { 3 }, { 1, 2 } }), Of({}), Of({ {} }), Of({ {}, {} }), Of({ { 0 } }) };
		++Held;
		if (Seen.size() != 10) { ++Faults; printf("FAULT: lists parted differently had the same sum (%zu of 10 apart)\n", Seen.size()); }
		TArray<FVector> Points; Points.Add(FVector(1.0, 2.0, 3.0));
		uint64 One = 0, Other = 0;
		TownSums::Add(One, Points);
		Points[0].Z = 3.0000000000000004;
		TownSums::Add(Other, Points);
		++Held;
		if (One == Other) { ++Faults; printf("FAULT: a point moved by the least a number can tell had the same sum\n"); }
	}
	if (argc > 1)
	{
		const size_t Many = static_cast<size_t>(atoi(argv[1])) << 20;
		std::vector<uint8> Much(Many, 7);
		const double Began = FPlatformTime::Seconds();
		const uint64 Sum = TownSums::Of(Much.data(), Many, 0);
		const double Took = FPlatformTime::Seconds() - Began;
		fprintf(stderr, "%zu MB summed in %.1f ms on one thread (%.1f GB a second; %016llx)\n", Many >> 20, Took * 1000.0, Many / Took / 1.0e9, (unsigned long long)Sum);
	}
	printf(Faults == 0 ? "SUM HOLDS: %d checks\n" : "SUM FAILS: %d checks\n", Held);
	return Faults == 0 ? 0 : 1;
}
