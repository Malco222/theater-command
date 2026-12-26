// Battle/PlainSea.h alone (tc.Speed.PlainSea): the sea cut into blocks, and which of them take the paint without whitecaps.
//   - the blocks are the sea as it is laid in one piece: the grid's own triangles, each once and with the same corners, and the
//     plain water round it covered once, on lines that meet;
//   - a block told far holds, in any picture of any eye, no point nearer along the way the camera looks than the fade's end:
//     eyes at every height, turned and rolled, lenses from 5 to 120 degrees, windows tall and wide, by both of Unreal's ways to
//     fit a lens to a window;
//   - it is not told near for nothing: how much of the water past the fade has the far paint;
//   - an eye that shakes turns no block to and fro.
// It says what it held, and ends with 1 where something did not hold.
#include "Battle/PlainSea.h"

#include <array>
#include <cstdio>
#include <random>
#include <set>

namespace
{
	int Checks = 0, Failed = 0;
	void Check(bool bHeld, const char* What)
	{
		++Checks;
		if (!bHeld)
		{
			++Failed;
			std::printf("FAILED: %s\n", What);
		}
	}

	struct V3
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
	};
	V3 operator+(const V3& A, const V3& B) { return { A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
	V3 operator*(const V3& A, double K) { return { A.X * K, A.Y * K, A.Z * K }; }

	void Blocks(const std::vector<PlainSea::Piece>& Sea)
	{
		using namespace PlainSea;
		const int Count = static_cast<int>(std::lround(2.0 * Inner / Cell));
		std::set<std::array<int, 3>> Whole, Laid;
		int Twice = 0;
		auto Square = [Count](std::set<std::array<int, 3>>& Into, int Row, int Col)
		{
			const int A = Row * (Count + 1) + Col, B = A + 1, D = A + Count + 1, E = D + 1;
			return (Into.insert({ A, B, E }).second ? 0 : 1) + (Into.insert({ A, E, D }).second ? 0 : 1);
		};
		for (int Row = 0; Row < Count; ++Row)
		{
			for (int Col = 0; Col < Count; ++Col)
			{
				Square(Whole, Row, Col);
			}
		}
		double Strips = 0.0;
		int Inside = 0;
		bool bPlaced = true, bOutside = true;
		for (const Piece& One : Sea)
		{
			if (One.Many == 0)
			{
				Strips += (One.East - One.West) * (One.North - One.South);
				bOutside = bOutside && (One.East <= -Inner || One.West >= Inner || One.North <= -Inner || One.South >= Inner);
				continue;
			}
			++Inside;
			// (where it says it lies is where its squares lie)
			bPlaced = bPlaced && One.West == -Inner + One.Col * Cell && One.East == -Inner + (One.Col + One.Many) * Cell
				&& One.South == -Inner + One.Row * Cell && One.North == -Inner + (One.Row + One.Many) * Cell;
			for (int R = 0; R < One.Many; ++R)
			{
				for (int C = 0; C < One.Many; ++C)
				{
					Twice += Square(Laid, One.Row + R, One.Col + C);
				}
			}
		}
		Check(Whole.size() == 2u * 192u * 192u && Laid == Whole && Twice == 0, "the blocks of the grid hold its triangles, each once");
		Check(bPlaced, "a block of the grid lies where its squares do");
		Check(bOutside && std::abs(Strips - (4.0 * Far * Far - 4.0 * Inner * Inner)) < 1.0, "the strips cover the water round the grid, and none of the grid");
		// (no two blocks over each other: with the areas right, each point is in one)
		bool bApart = true;
		for (std::size_t A = 0; A < Sea.size(); ++A)
		{
			for (std::size_t B = A + 1; B < Sea.size(); ++B)
			{
				bApart = bApart && (Sea[A].East <= Sea[B].West || Sea[B].East <= Sea[A].West || Sea[A].North <= Sea[B].South || Sea[B].North <= Sea[A].South);
			}
		}
		Check(bApart, "no two blocks lie over each other");
		std::printf("%zu blocks, %d of them of the grid's squares\n", Sea.size(), Inside);
	}

	void Pictures(const std::vector<PlainSea::Piece>& Sea, int Eyes)
	{
		using namespace PlainSea;
		std::mt19937_64 Dice(1941);
		auto From = [&Dice](double A, double B) { return std::uniform_real_distribution<double>(A, B)(Dice); };
		long long Hits = 0, OnFar = 0, Wrong = 0;
		double Closest = 1e30, RaidFar = 0.0, RaidPast = 0.0, RaidWater = 0.0;
		for (int Eye = 0; Eye < Eyes; ++Eye)
		{
			// (every other eye a raid's: 55 degrees, a wide window, 1 to 5 km up, looking a little down over the battle)
			const bool bRaid = Eye % 2 == 0;
			const V3 At{ From(bRaid ? -12000.0 : -60000.0, bRaid ? 12000.0 : 60000.0), From(bRaid ? -12000.0 : -60000.0, bRaid ? 12000.0 : 60000.0),
				bRaid ? From(1000.0, 5000.0) : std::exp(From(std::log(1.0), std::log(15000.0))) };
			const double Yaw = From(0.0, 6.283185307179586), Pitch = bRaid ? From(-0.6, 0.0) : From(-1.57, 0.8), Roll = bRaid ? 0.0 : From(-3.14, 3.14);
			const V3 Ahead{ std::cos(Pitch) * std::cos(Yaw), std::cos(Pitch) * std::sin(Yaw), std::sin(Pitch) };
			const V3 Right0{ -std::sin(Yaw), std::cos(Yaw), 0.0 };
			const V3 Up0{ -std::sin(Pitch) * std::cos(Yaw), -std::sin(Pitch) * std::sin(Yaw), std::cos(Pitch) };
			const V3 Right = Right0 * std::cos(Roll) + Up0 * std::sin(Roll), Up = Up0 * std::cos(Roll) + Right0 * -std::sin(Roll);
			const double Lens = bRaid ? 55.0 : From(5.0, 120.0), Aspect = bRaid ? From(1.5, 1.8) : From(0.5, 3.6);
			// (Unreal's two ways: the lens is the picture's width; or the height is what the lens has at 16 to 9)
			const double Half = std::tan(Lens * 3.14159265358979323846 / 360.0);
			const bool bKeepsHeight = Dice() % 2 == 0;
			const double Tall = bKeepsHeight ? Half * 9.0 / 16.0 : Half / Aspect, Wide = bKeepsHeight ? Tall * Aspect : Half;
			const double End = FadeEnd(bRaid ? 4000.0 : From(500.0, 6000.0), bRaid ? 6000.0 : From(500.0, 6000.0), 500.0, 2800.0);
			const double Reaches = Reach(End, Lens, Aspect);
			std::vector<bool> bFar(Sea.size());
			for (std::size_t K = 0; K < Sea.size(); ++K)
			{
				// (the hardest case: a block that was far already, which stays so to the last metre)
				bFar[K] = IsFar(Off(Sea[K], At.X, At.Y, At.Z), Reaches, !bRaid || Dice() % 2 == 0);
			}
			for (int Ray = 0; Ray < 900; ++Ray)
			{
				// (a point of the picture, its corners and edges as often as its middle)
				const double Sx = Ray < 4 ? (Ray & 1 ? 1.0 : -1.0) : From(-1.0, 1.0), Sy = Ray < 4 ? (Ray & 2 ? 1.0 : -1.0) : From(-1.0, 1.0);
				const V3 Along = Ahead + Right * (Sx * Wide) + Up * (Sy * Tall);
				if (Along.Z >= -1e-9)
				{
					continue;
				}
				const double Depth = At.Z / -Along.Z; // (Along goes one unit ahead of the camera: this is the paint's own depth)
				const double X = At.X + Along.X * Depth, Y = At.Y + Along.Y * Depth;
				if (std::abs(X) >= Far || std::abs(Y) >= Far)
				{
					continue;
				}
				for (std::size_t K = 0; K < Sea.size(); ++K)
				{
					const Piece& One = Sea[K];
					if (X < One.West || X > One.East || Y < One.South || Y > One.North)
					{
						continue;
					}
					++Hits;
					RaidWater += bRaid;
					RaidPast += bRaid && Depth >= End;
					if (bFar[K])
					{
						++OnFar;
						RaidFar += bRaid;
						Closest = std::min(Closest, Depth / End);
						Wrong += Depth < End * (1.0 - 1e-9);
					}
					break;
				}
			}
		}
		Check(Hits > 100000 && OnFar > 20000, "the pictures hold enough water to tell");
		Check(Wrong == 0, "no point of a far block is nearer than the fade's end");
		Check(RaidFar > 0.5 * RaidPast, "most of the water past the fade has the far paint, from a raid's eye");
		std::printf("%lld points of water in %d pictures, %lld of them on far blocks, the nearest at %.4f of the fade's end\n", Hits, Eyes, OnFar, Closest);
		std::printf("a raid's eye 1 to 5 km up: %.0f %% of its water is past the fade, %.0f %% has the far paint\n", 100.0 * RaidPast / RaidWater, 100.0 * RaidFar / RaidWater);
	}

	void Steady(const std::vector<PlainSea::Piece>& Sea)
	{
		using namespace PlainSea;
		std::mt19937_64 Dice(7);
		std::uniform_real_distribution<double> Shake(-20.0, 20.0);
		const double Reaches = Reach(FadeEnd(4000.0, 6000.0, 500.0, 2800.0), 55.0, 1.6);
		std::vector<bool> bFar(Sea.size(), false);
		int Turns = 0, First = 0;
		for (int Frame = 0; Frame < 2000; ++Frame)
		{
			const double X = 700.0 + Shake(Dice);
			const double Y = -1300.0 + Shake(Dice);
			const double Z = 4100.0 + Shake(Dice);
			for (std::size_t K = 0; K < Sea.size(); ++K)
			{
				const bool bNow = IsFar(Off(Sea[K], X, Y, Z), Reaches, bFar[K]);
				(Frame == 0 ? First : Turns) += bNow != bFar[K];
				bFar[K] = bNow;
			}
		}
		Check(First > 100 && Turns <= 4, "an eye that shakes 20 m turns no block to and fro");
		// (an eye that comes from far and goes back: every block is near again before any point of it could be within reach)
		int Late = 0;
		for (int Step = 0; Step <= 4000; ++Step)
		{
			const double X = -100000.0 + 50.0 * Step;
			for (std::size_t K = 0; K < Sea.size(); ++K)
			{
				const double Distance = Off(Sea[K], X, 5000.0, 900.0);
				bFar[K] = IsFar(Distance, Reaches, bFar[K]);
				Late += bFar[K] && Distance < Reaches;
			}
		}
		Check(Late == 0, "a block is near again before a point of it comes within reach");
		std::printf("%d of %zu blocks far from 4,100 m up; %d turns in 2,000 shaken pictures\n", First, Sea.size(), Turns);
	}
}

int main(int Given, char** Words)
{
	using namespace PlainSea;
	const std::vector<Piece> Sea = Cut();
	Blocks(Sea);
	Pictures(Sea, Given > 1 ? std::atoi(Words[1]) : 4000);
	Steady(Sea);
	Check(!FormOf(true, true).Near, "a sea that mirrors the sky and has a shore keeps the whole paint");
	Check(FormOf(true, false).Near && !FormOf(true, false).Beyond, "a fleet action's has one form");
	Check(FormOf(false, true).Beyond && FormOf(false, false).Beyond, "an air battle's has two");
	std::printf("plain_sea blocks: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
