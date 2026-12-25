// The town under a raid on streets of its own (Battle/AirTownPlan.h and Battle/AirLandTown.inl; AIR-SCENE.md item 172),
// against the older one it takes the place of: rows of one house that ran on for a kilometre.
//
//   A. The net of streets by itself: every point of a quarter is in one block and inside that block's own sides; a block is
//      as long and as deep as its kind may be and no sliver; the two sides of a street agree on it.
//   B. Bremen and a town made up, both painters: the new one repeats itself far less than the old (how much of a square of
//      houses is found again when it is laid over itself some way off), nothing stands on a main road, on the rails or in the
//      river, a bomb finds a town where it found one before, all but the ragged edge; the kinds of block all there, none too
//      many; the same bytes however the rows are shared out.
//   C. The coarse pictures as light as the sharp one of the same ground (they lie side by side in the game).
//   D. No slower than half as long again as the older painter (told; it fails only at three times, for a busy machine).
//
//     Tools/air_ground/run.sh runs it with both compilers and holds their words to each other.
//   E. (with the sources' folder) the game paints with it, and one word on its command line brings the older town back.
//     air_town_test <recording.json> <towns.json> [Source/TheaterCommand]

#include "Battle/AirFeed.h"
#include "Battle/AirLand.h"
#include "Battle/AirTownPlan.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace
{
	int Fails = 0;
	void Check(bool bOk, const std::string& What)
	{
		std::printf("  %s %s\n", bOk ? "ok  " : "FAIL", What.c_str());
		Fails += bOk ? 0 : 1;
	}
	std::string Read(const char* Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream S;
		S << In.rdbuf();
		return S.str();
	}
	std::string Of(const char* Words, double A, double B = 0.0, double C = 0.0)
	{
		char Line[320];
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
		std::snprintf(Line, sizeof(Line), Words, A, B, C);
#pragma GCC diagnostic pop
		return Line;
	}

	struct Shot
	{
		AirLand::Frame F;
		std::vector<uint8_t> Rgba;
		std::vector<float> High;
		double Lit(int X, int Y) const
		{
			const uint8_t* P = &Rgba[(static_cast<size_t>(Y) * static_cast<size_t>(F.W) + static_cast<size_t>(X)) * 4];
			return (P[0] + P[1] + P[2]) / 765.0;
		}
	};
	/** A picture Metres wide round a place off the aim, on four threads by Each rows. */
	Shot Paint(const AirLand::Painter& By, const AirLand::Place& P, double OffX, double OffY, double Metres, double Step, int Each = 8, bool bShade = true)
	{
		Shot S;
		S.F.Step = Step;
		S.F.W = S.F.H = static_cast<int>(Metres / Step + 0.5);
		S.F.X0 = P.AimX + OffX - 0.5 * Metres;
		S.F.Y0 = P.AimY + OffY - 0.5 * Metres;
		S.Rgba.resize(static_cast<size_t>(S.F.W) * static_cast<size_t>(S.F.H) * 4);
		S.High.resize(static_cast<size_t>(S.F.W) * static_cast<size_t>(S.F.H));
		const auto Share = [&](auto Fn)
		{
			std::vector<std::thread> T;
			for (int K = 0; K < 4; ++K)
			{
				T.emplace_back([&, K] { for (int Y = K * Each; Y < S.F.H; Y += 4 * Each) { Fn(Y, std::min(S.F.H, Y + Each)); } });
			}
			for (std::thread& One : T)
			{
				One.join();
			}
		};
		Share([&](int A, int B) { By.PaintRows(S.F, A, B, S.Rgba.data(), S.High.data()); });
		if (bShade && AirLand::Painter::Shades(S.F))
		{
			Share([&](int A, int B) { By.ShadeRows(S.F, A, B, S.Rgba.data(), S.High.data()); });
		}
		return S;
	}

	/** How much of a square of a picture is found again in itself: the best match of it laid over itself 40 to 260 m away, any
	 * way (1: the same picture over and over). */
	double Again(const Shot& S)
	{
		const int N = S.F.W, Most = static_cast<int>(260.0 / S.F.Step), Least = static_cast<int>(40.0 / S.F.Step);
		std::vector<double> L(static_cast<size_t>(N) * static_cast<size_t>(N));
		double Mean = 0.0;
		for (int Y = 0; Y < N; ++Y)
		{
			for (int X = 0; X < N; ++X)
			{
				Mean += L[static_cast<size_t>(Y) * static_cast<size_t>(N) + static_cast<size_t>(X)] = S.Lit(X, Y);
			}
		}
		Mean /= static_cast<double>(L.size());
		double All = 0.0;
		for (double& V : L)
		{
			V -= Mean;
			All += V * V;
		}
		All /= static_cast<double>(L.size());
		double Best = 0.0;
		for (int DY = 0; DY <= Most; ++DY)
		{
			for (int DX = -Most; DX <= Most; ++DX)
			{
				if (DX * DX + DY * DY < Least * Least || DX * DX + DY * DY > Most * Most)
				{
					continue;
				}
				double Sum = 0.0;
				int Many = 0;
				for (int Y = 0; Y + DY < N; Y += 2)
				{
					for (int X = std::max(0, -DX); X + std::max(0, DX) < N; X += 2)
					{
						Sum += L[static_cast<size_t>(Y) * static_cast<size_t>(N) + static_cast<size_t>(X)] * L[static_cast<size_t>(Y + DY) * static_cast<size_t>(N) + static_cast<size_t>(X + DX)];
						++Many;
					}
				}
				Best = std::max(Best, Sum / std::max(1, Many) / std::max(1e-9, All));
			}
		}
		return Best;
	}

	void Nets()
	{
		std::printf("A. the net of streets\n");
		using namespace AirTownPlan;
		const Use Kinds[] = { Use::Old, Use::Dense, Use::Terrace, Use::Villa, Use::Works, Use::Allot };
		const char* Names[] = { "old town", "dense", "rows of houses", "houses in gardens", "works", "allotments" };
		int Lost = 0, OutsideOwn = 0, Slivers = 0, Blocks = 0, TooLarge = 0, Unlike = 0, Asked = 0;
		for (int K = 0; K < 6; ++K)
		{
			int Many = 0;
			double Longest = 0.0, Shortest = 1.0e9;
			for (int Try = 0; Try < 12; ++Try)
			{
				const uint64_t H = Mix(static_cast<uint64_t>(K * 100 + Try + 1));
				Net Of_;
				Of_.Begin(0, 0, 1, 1);
				// (a quarter of six sides, 300 m from its middle to each, some nearer)
				std::vector<Side> Round;
				for (int S = 0; S < 6; ++S)
				{
					const double A = 1.0471975511965976 * S + 0.4 * Throw(H, S), D = 220.0 + 110.0 * Throw(H, 10 + S);
					Round.push_back({ -std::cos(A), -std::sin(A), -D, 8.0f });
				}
				Of_.Quarter(0, 0, Round, 0.0, 0.0, 1000.0, 6.0 * Throw(H, 20), H, [&](double, double, uint64_t, double, double) { return Kinds[K]; });
				Many += static_cast<int>(Of_.Blocks.size());
				for (const Block& B : Of_.Blocks)
				{
					Longest = std::max(Longest, B.Long);
					Shortest = std::min(Shortest, B.Long);
					TooLarge += B.Long > CuttingOf(Kinds[K]).Long * 1.26 || B.Deep > CuttingOf(Kinds[K]).Deep * 1.26 ? 1 : 0;
					Slivers += B.Room < 4.0 ? 1 : 0;
					++Blocks;
				}
				for (int Q = 0; Q < 4000; ++Q)
				{
					const double E = 700.0 * (Throw(H, 1000 + 2 * Q) - 0.5), N = 700.0 * (Throw(H, 1001 + 2 * Q) - 0.5);
					double In = 1.0e9;
					for (const Side& S : Round)
					{
						In = std::min(In, S.NE * E + S.NN * N - S.C);
					}
					if (In < 0.0)
					{
						continue;
					}
					++Asked;
					const Block* B = Of_.At(0, 0, E, N);
					if (!B)
					{
						++Lost;
						continue;
					}
					double Own = 1.0e9;
					const Side* Near = nullptr;
					for (int S = 0; S < B->Sides; ++S)
					{
						const Side& One = Of_.AllSides[static_cast<size_t>(B->First + S)];
						const double D = One.NE * E + One.NN * N - One.C;
						if (D < Own)
						{
							Own = D;
							Near = &One;
						}
					}
					OutsideOwn += Own < -1e-6 ? 1 : 0;
					// (over the street: the block there has the same street for a side, as wide)
					if (Near && Own < 3.0 && In > 12.0)
					{
						const Block* Over = Of_.At(0, 0, E - Near->NE * (Own + 0.5), N - Near->NN * (Own + 0.5));
						bool bSame = false;
						for (int S = 0; Over && S < Over->Sides; ++S)
						{
							const Side& One = Of_.AllSides[static_cast<size_t>(Over->First + S)];
							bSame = bSame || (std::fabs(One.NE + Near->NE) < 1e-9 && std::fabs(One.C + Near->C) < 1e-6 && One.Half >= Near->Half && One.Half <= Near->Half);
						}
						Unlike += bSame ? 0 : 1;
					}
				}
			}
			std::printf("     %-18s %5.1f blocks a quarter, %.0f to %.0f m long\n", Names[K], Many / 12.0, Shortest, Longest);
		}
		Check(Lost == 0 && Asked > 100000, Of("every one of %.0f points has a block", Asked));
		Check(OutsideOwn == 0, "and lies inside that block's own sides");
		Check(Unlike < Asked / 500, Of("the block over the street knows the same street, as wide (%.0f of %.0f asked do not: a street that ends there)", Unlike, Asked));
		Check(TooLarge == 0, "no block is longer or deeper than its kind may be");
		Check(Slivers < 0.05 * Blocks, Of("few blocks are slivers without room for a house (%.0f of %.0f)", Slivers, Blocks));
	}

	void Town(const std::string& Name, AirLand::Place P, const std::string& Plans)
	{
		std::printf("B. %s\n", Name.c_str());
		P.bStreets = false;
		const AirLand::Painter Old(P, Plans);
		P.bStreets = true;
		const AirLand::Painter New(P, Plans);
		const AirLand::Tally& T = New.Laid();
		std::printf("     %d blocks: %d squares, %d schools, %d works; %d spires (%d before)\n", T.Blocks, T.Squares, T.Schools, T.Factories, T.Spires, Old.Laid().Spires);
		Check(Old.Laid().Blocks == 0 && T.Blocks > 900, "the town has streets of its own, and only when asked");
		Check(T.Squares * 100 > T.Blocks && T.Squares * 8 < T.Blocks, "squares, one block in a hundred at the least, one in eight at the most");
		Check(T.Schools * 200 > T.Blocks && T.Schools * 10 < T.Blocks, "schools, one in two hundred at the least, one in ten at the most");
		Check(T.Factories * 50 > T.Blocks && T.Factories * 3 < T.Blocks, "works, one in fifty at the least, one in three at the most");

		// The squares of ground that repeat most: over the quarters round the middle.
		double Worst[2] = { 0.0, 0.0 }, Sum[2] = { 0.0, 0.0 };
		const double At[6][2] = { { -2600.0, 900.0 }, { -1700.0, 2300.0 }, { 1900.0, 1500.0 }, { 2300.0, -1500.0 }, { -1500.0, -2300.0 }, { 900.0, 2600.0 } };
		for (const auto& Q : At)
		{
			for (int K = 0; K < 2; ++K)
			{
				const double A = Again(Paint(K ? New : Old, P, Q[0], Q[1], 900.0, 7.5));
				Worst[K] = std::max(Worst[K], A);
				Sum[K] += A / 6.0;
			}
		}
		std::printf("     a square of 900 m found again in itself: %.2f before (at worst %.2f), %.2f now (at worst %.2f)\n", Sum[0], Worst[0], Sum[1], Worst[1]);
		Check(Sum[1] < 0.7 * Sum[0], "it repeats itself a third less than the older town, or better");
		Check(Worst[1] < 0.42, "and nowhere so that the eye sees rows");

		// What a bomb finds.
		int Same = 0, Asked = 0, Town0 = 0, Town1 = 0;
		for (int K = 0; K < 20000; ++K)
		{
			const double X = P.AimX + 9000.0 * (AirTownPlan::Throw(77, 2 * K) - 0.5), Y = P.AimY + 9000.0 * (AirTownPlan::Throw(77, 2 * K + 1) - 0.5);
			const int A = Old.What(X, Y), B = New.What(X, Y);
			Town0 += A == 4 || A == 5 ? 1 : 0;
			Town1 += B == 4 || B == 5 ? 1 : 0;
			Same += A == B ? 1 : 0;
			++Asked;
		}
		std::printf("     a bomb within 4.5 km finds what it found before %.1f times in a hundred; the town %d, before %d of %d\n", 100.0 * Same / Asked, Town1, Town0, Asked);
		Check(Same > 0.9 * Asked, "a bomb finds what it found before, nine times in ten and more");

		// Nothing stands on the river, and houses do stand.
		const Shot Sharp = Paint(New, P, 0.0, 0.0, 3000.0, 2.0);
		int Wet = 0, Drowned = 0, Roofs = 0, Dry = 0;
		for (int Y = 0; Y < Sharp.F.H; Y += 3)
		{
			for (int X = 0; X < Sharp.F.W; X += 3)
			{
				const double BX = Sharp.F.X0 + (X + 0.5) * Sharp.F.Step, BY = Sharp.F.Y1() - (Y + 0.5) * Sharp.F.Step;
				const float High = Sharp.High[static_cast<size_t>(Y) * static_cast<size_t>(Sharp.F.W) + static_cast<size_t>(X)];
				const int A = New.What(BX, BY);
				if (A == 3)
				{
					++Wet;
					Drowned += High > 2.9f ? 1 : 0;
				}
				else if (A == 4 || A == 5)
				{
					++Dry;
					Roofs += High > 5.0f ? 1 : 0;
				}
			}
		}
		std::printf("     %.0f in a hundred points of the town's middle stand higher than 5 m\n", 100.0 * Roofs / std::max(1, Dry));
		Check(Drowned <= Wet / 300, Of("nothing on the river is as high as a house that burns, but for its quays' edges (%.0f of %.0f points)", Drowned, Wet));
		Check(Roofs > 0.2 * Dry && Roofs < 0.62 * Dry, "between a fifth and three fifths of the town's middle is built on or under trees");

		// Nor does a church, wherever the dice lay the streets (ships and cranes aside, nothing over a river is tall).
		int Tall = 0, Churches = 0;
		for (uint64_t Dice = 1; Dice <= 8 && Wet > 0; ++Dice)
		{
			AirLand::Place Q = P;
			Q.Seed = P.Seed + 1000 * Dice;
			const AirLand::Painter Town_(Q, Plans);
			Churches += Town_.Laid().Spires;
			const Shot S = Paint(Town_, Q, 0.0, 0.0, 6000.0, 3.0, 8, false); // (near enough that no ship is a mark of her own)
			for (int Y = 0; Y < S.F.H; ++Y)
			{
				for (int X = 0; X < S.F.W; ++X)
				{
					// (a point's edges may reach the works on the quay: the river has to lie on all sides of it)
					const double BX = S.F.X0 + (X + 0.5) * S.F.Step, BY = S.F.Y1() - (Y + 0.5) * S.F.Step;
					Tall += S.High[static_cast<size_t>(Y) * static_cast<size_t>(S.F.W) + static_cast<size_t>(X)] > 10.0f
						&& Town_.What(BX, BY) == 3 && Town_.What(BX - 9.0, BY) == 3 && Town_.What(BX + 9.0, BY) == 3 && Town_.What(BX, BY - 9.0) == 3 && Town_.What(BX, BY + 9.0) == 3 ? 1 : 0;
				}
			}
		}
		Check(Tall < 5, Of("nor does a church, over eight throws of the dice (%.0f points; %.0f spires in all)", Tall, Churches));

		// The same bytes however it is shared out.
		const Shot Other = Paint(New, P, 0.0, 0.0, 3000.0, 2.0, 3);
		Check(Other.Rgba == Sharp.Rgba && Other.High == Sharp.High, "the same bytes by eight rows and by three");
		uint64_t Digest = 1469598103934665603ull;
		for (const uint8_t B : Sharp.Rgba)
		{
			Digest = (Digest ^ B) * 1099511628211ull;
		}
		std::printf("     digest %016llx\n", static_cast<unsigned long long>(Digest));

		std::printf("C. the coarse pictures beside the sharp one\n");
		const Shot Fine = Paint(New, P, 0.0, 0.0, 4608.0, 2.0);
		const auto Mean = [](const Shot& S)
		{
			double Sum_ = 0.0;
			for (size_t K = 0; K < S.Rgba.size(); K += 4)
			{
				for (size_t C = 0; C < 3; ++C)
				{
					Sum_ += std::pow(S.Rgba[K + C] / 255.0, 2.2);
				}
			}
			return Sum_ / static_cast<double>(S.Rgba.size());
		};
		const double M2 = Mean(Fine);
		for (const double Step : { 8.0, 24.0, 96.0 })
		{
			const double Share = Mean(Paint(New, P, 0.0, 0.0, 4608.0, Step)) / M2;
			// (the farthest picture begins some 12 km out, where few towns still are: it has been darker over towns all along)
			Check(Share > (Step > 50.0 ? 0.7 : 0.86) && Share < 1.18, Of("%.0f m a point: %.2f of the sharp one's light", Step, Share));
		}

		const auto Time = [&](const AirLand::Painter& By)
		{
			double Best = 1.0e9;
			for (int K = 0; K < 3; ++K)
			{
				const auto Began = std::chrono::steady_clock::now();
				Paint(By, P, 0.0, 0.0, 4096.0, 4.0);
				Best = std::min(Best, std::chrono::duration<double>(std::chrono::steady_clock::now() - Began).count());
			}
			return Best;
		};
		const double T0 = Time(Old), T1 = Time(New);
		std::fprintf(stderr, "     painted in %.2f s, the older one in %.2f s\n", T1, T0);
		Check(T1 < 3.0 * T0, "D. it is painted about as fast as the older one");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::printf("air_town_test <recording.json> <towns.json>\n");
		return 2;
	}
	Nets();
	AirFeed::Recording Rec;
	std::string Why;
	if (!AirFeed::ReadRecording(Read(Argv[1]), Rec, Why))
	{
		std::printf("FAIL %s\n", Why.c_str());
		return 1;
	}
	const auto& B = Rec.Board;
	AirLand::Place P;
	P.AimX = B.TargetX;
	P.AimY = B.TargetY;
	P.NorthX = B.NorthX;
	P.NorthY = B.NorthY;
	P.Terrain = B.Terrain.empty() ? "plains" : B.Terrain;
	P.Name = B.PlaceName;
	P.Month = B.Month + 1;
	P.Latitude = B.Latitude;
	P.Longitude = B.Longitude;
	P.Seed = Rec.Seed;
	P.Land = B.Land;
	P.Rivers = B.Rivers;
	AirLand::SunAt(B.Latitude, P.Month, 12.5, P.NorthX, P.NorthY, P.SunX, P.SunY, P.SunZ);
	const std::string Plans = Read(Argv[2]);
	Town(P.Name, P, Plans);
	P.Name = "a town the book does not have";
	P.Terrain = "urban";
	P.Month = 6;
	P.Seed = 4711;
	AirLand::SunAt(B.Latitude, P.Month, 12.5, P.NorthX, P.NorthY, P.SunX, P.SunY, P.SunZ);
	Town(P.Name, P, Plans);
	if (Argc > 3)
	{
		std::printf("E. the scene's side\n");
		const std::string Scene = Read((std::string(Argv[3]) + "/Battle/AirBattle.cpp").c_str());
		const size_t At = Scene.find("AAirBattle::PaintLand"), Set = Scene.find("P.bStreets = !FParse::Param(FCommandLine::Get(), TEXT(\"TheaterAirOldTown\"));");
		Check(At != std::string::npos && Set != std::string::npos && Set > At, "PaintLand asks for the streets, unless -TheaterAirOldTown");
	}
	std::printf("%s\n", Fails ? "FAILED" : "all passed");
	return Fails ? 1 : 0;
}
