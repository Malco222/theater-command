// The craters bombs leave on the painted country (AirLand::Painter::Scar with Place::bCraters; AIR-SCENE.md item 195), against
// the older ones: every bomb the same round dark spot in a ring, so that a stick of bombs was a row of ovals.
//
//   A. Off, a scar is the older one to the byte (its digests, taken before the new ones were written), whichever way round the
//      red and the blue lie.
//   B. No two alike: 200 bombs of one weight, their holes' sizes and outlines; none out of its place; heavier bombs' larger.
//   C. A hole is dark and what is thrown out of it lighter than it, the heap's lit side toward the sun; twenty bombs on one spot
//      do not make it black.
//   D. The near picture and the finer one over the town have the same hole in the same place.
//   E. The box it names holds every texel it changed; at a picture's edge and out of it nothing is written past it.
//   F. What a hundred cost.
//   G. (with the sources' folder) the game asks for them, and one word on its command line brings the older ones back.
//
//     Tools/air_ground/run.sh runs it with both compilers and holds their words to each other.
//     air_crater_test <recording.json> <towns.json> [Source/TheaterCommand]

#include "ground_shots.h"

#include "Battle/AirFeed.h"
#include "Battle/AirLand.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace
{
	using namespace GroundShots;

	// (the older scar over a grey of 100: 250 kg at 2 m a point, 500 kg at 8 m)
	constexpr uint64_t OldTwo = 0x059888e1074c05d7ull, OldEight = 0x85225b2ce0f33359ull;

	/** Flat ground of one colour, for a scar to be seen on alone. */
	struct Sheet
	{
		AirLand::Frame F;
		std::vector<uint8_t> Px;
		Sheet(double X, double Y, double Step, int Side)
		{
			F.Step = Step;
			F.W = F.H = Side;
			F.X0 = X - 0.5 * Side * Step;
			F.Y0 = Y - 0.5 * Side * Step;
			Px.assign(static_cast<size_t>(Side) * Side * 4, 100);
		}
		double Lit(int K, int J) const
		{
			const uint8_t* P = &Px[(static_cast<size_t>(J) * F.W + K) * 4];
			return (P[0] + P[1] + P[2]) / 3.0;
		}
		uint64_t Digest() const
		{
			uint64_t H = 1469598103934665603ull;
			for (const uint8_t B : Px)
			{
				H = (H ^ B) * 1099511628211ull;
			}
			return H;
		}
	};

	/** The hole of a sheet's scar: its dark texels' area in square metres, their middle, and how much longer than wide. */
	struct Hole
	{
		double Area = 0.0, X = 0.0, Y = 0.0, Long = 1.0;
	};
	Hole HoleOf(const Sheet& S)
	{
		Hole H;
		double N = 0.0, XX = 0.0, YY = 0.0, XY = 0.0;
		for (int J = 0; J < S.F.H; ++J)
		{
			for (int K = 0; K < S.F.W; ++K)
			{
				if (S.Lit(K, J) >= 82.0)
				{
					continue;
				}
				const double X = S.F.X0 + (K + 0.5) * S.F.Step, Y = S.F.Y1() - (J + 0.5) * S.F.Step;
				N += 1.0;
				H.X += X;
				H.Y += Y;
				XX += X * X;
				YY += Y * Y;
				XY += X * Y;
			}
		}
		H.X /= std::max(1.0, N);
		H.Y /= std::max(1.0, N);
		XX = XX / std::max(1.0, N) - H.X * H.X;
		YY = YY / std::max(1.0, N) - H.Y * H.Y;
		XY = XY / std::max(1.0, N) - H.X * H.Y;
		const double Half = 0.5 * (XX + YY), Off = std::sqrt(std::max(0.0, 0.25 * (XX - YY) * (XX - YY) + XY * XY));
		H.Long = std::sqrt((Half + Off) / std::max(1.0e-6, Half - Off));
		H.Area = N * S.F.Step * S.F.Step;
		return H;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::printf("usage: air_crater_test <recording.json> <towns.json> [Source/TheaterCommand]\n");
		return 2;
	}
	AirFeed::Recording Rec;
	std::string Why;
	if (!AirFeed::ReadRecording(Read(Argv[1]), Rec, Why))
	{
		std::printf("FAIL %s\n", Why.c_str());
		return 1;
	}
	const auto& B = Rec.Board;
	const std::string Plans = Read(Argv[2]);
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
	const AirLand::Painter Old(P, Plans);
	P.bCraters = true;
	const AirLand::Painter New(P, Plans);
	int Box[4];

	std::printf("A. off\n");
	{
		Sheet Two(P.AimX, P.AimY, 2.0, 64), Eight(P.AimX, P.AimY, 8.0, 32), Blue = Two;
		Old.Scar(Two.F, P.AimX + 3.3, P.AimY - 2.1, 250.0, Two.Px.data(), false, Box);
		Old.Scar(Eight.F, P.AimX + 3.3, P.AimY - 2.1, 500.0, Eight.Px.data(), true, Box);
		Old.Scar(Blue.F, P.AimX + 3.3, P.AimY - 2.1, 250.0, Blue.Px.data(), true, Box);
		std::printf("  digests %016llx %016llx\n", static_cast<unsigned long long>(Two.Digest()), static_cast<unsigned long long>(Eight.Digest()));
		Check(Two.Digest() == OldTwo && Eight.Digest() == OldEight, "the older scar to the byte");
		Sheet Red(P.AimX, P.AimY, 2.0, 64), Turned = Red;
		New.Scar(Red.F, P.AimX + 3.3, P.AimY - 2.1, 250.0, Red.Px.data(), false, Box);
		New.Scar(Turned.F, P.AimX + 3.3, P.AimY - 2.1, 250.0, Turned.Px.data(), true, Box);
		int Other = 0;
		for (size_t I = 0; I < Red.Px.size(); I += 4)
		{
			Other += Red.Px[I] != Turned.Px[I + 2] || Red.Px[I + 1] != Turned.Px[I + 1] || Red.Px[I + 2] != Turned.Px[I] || Red.Px[I + 3] != 100;
			Other += Two.Px[I] != Blue.Px[I + 2];
		}
		Check(Other == 0, "the same scar with the blue first, old and new, and what is not colour left alone");
	}

	// (open fields away from the town: found, not guessed)
	double FX = P.AimX, FY = P.AimY;
	for (double Out = 5000.0; New.What(FX, FY) != 1 && Out < 12000.0; Out += 90.0)
	{
		FX = P.AimX + Out;
		FY = P.AimY + 0.4 * Out;
	}
	Check(New.What(FX, FY) == 1, "a field to bomb");

	std::printf("B. no two alike\n");
	{
		std::set<uint64_t> Kinds;
		double Least = 1.0e9, Most = 0.0, Sum = 0.0, Far = 0.0, Longest = 0.0;
		for (int I = 0; I < 200; ++I)
		{
			const double X = FX + 32.0 * (I % 20), Y = FY + 32.0 * (I / 20);
			Sheet S(X, Y, 1.0, 72);
			New.Scar(S.F, X, Y, 250.0, S.Px.data(), false, Box);
			Kinds.insert(S.Digest());
			const Hole H = HoleOf(S);
			Least = std::min(Least, H.Area);
			Most = std::max(Most, H.Area);
			Sum += H.Area / 200.0;
			Far = std::max(Far, std::hypot(H.X - X, H.Y - Y));
			Longest = std::max(Longest, H.Long);
		}
		std::printf("  the hole %.0f square metres on average, %.0f to %.0f, up to %.1f times as long as wide, at most %.1f m from where the bomb fell\n", Sum, Least, Most, Longest, Far);
		Check(Kinds.size() == 200, "200 bombs of one weight, 200 craters");
		Check(Least > 25.0 && Most > 2.0 * Least && Sum > 60.0 && Sum < 160.0, "of many sizes about that of the older one, 79 square metres");
		Check(Longest > 1.3 && Longest < 2.2 && Far < 8.0, "some longer than wide, none out of its place");
		Sheet Small(FX, FY, 1.0, 96), Big(FX, FY, 1.0, 96);
		New.Scar(Small.F, FX, FY, 100.0, Small.Px.data(), false, Box);
		New.Scar(Big.F, FX, FY, 1000.0, Big.Px.data(), false, Box);
		Check(HoleOf(Big).Area > 3.5 * HoleOf(Small).Area, "a heavy bomb's larger");
	}

	std::printf("C. its light\n");
	{
		const double SL = std::hypot(P.SunX, P.SunY), SX = P.SunX / SL, SY = P.SunY / SL;
		double Pit = 0.0, PitN = 0.0, Sunny = 0.0, SunnyN = 0.0, Shady = 0.0, ShadyN = 0.0, Wall = 0.0, WallN = 0.0, Near = 0.0, NearN = 0.0;
		for (int I = 0; I < 60; ++I)
		{
			const double X = FX + 32.0 * (I % 20), Y = FY + 32.0 * (I / 20);
			Sheet S(X, Y, 1.0, 72);
			New.Scar(S.F, X, Y, 250.0, S.Px.data(), false, Box);
			const Hole H = HoleOf(S);
			const double R = std::sqrt(H.Area / 3.14159265);
			for (int J = 0; J < S.F.H; ++J)
			{
				for (int K = 0; K < S.F.W; ++K)
				{
					const double DX = S.F.X0 + (K + 0.5) - H.X, DY = S.F.Y1() - (J + 0.5) - H.Y, D = std::hypot(DX, DY), To = (DX * SX + DY * SY) / std::max(0.1, D), L = S.Lit(K, J);
					if (D < 0.45 * R) { Pit += L; PitN += 1.0; }
					else if (D < 0.8 * R && To < -0.7) { Wall += L; WallN += 1.0; }
					else if (D < 0.8 * R && To > 0.7) { Near += L; NearN += 1.0; }
					else if (D > 1.15 * R && D < 1.45 * R && To > 0.7) { Sunny += L; SunnyN += 1.0; }
					else if (D > 1.15 * R && D < 1.45 * R && To < -0.7) { Shady += L; ShadyN += 1.0; }
				}
			}
		}
		Pit /= PitN; Sunny /= SunnyN; Shady /= ShadyN; Wall /= WallN; Near /= NearN;
		std::printf("  the pit %.0f, its wall toward the sun %.0f and the far one %.0f; the heap's sunny side %.0f, the other %.0f; the field 100\n", Pit, Near, Wall, Sunny, Shady);
		Check(Pit < 60.0 && Sunny > Pit + 20.0 && Shady > Pit + 10.0, "a dark hole in lighter earth");
		Check(Sunny > Shady + 4.0 && Wall > Near + 10.0, "the sun on the heap's near side and on the pit's far wall");
		Sheet Many(FX, FY, 1.0, 96), Few = Many;
		for (int I = 0; I < 20; ++I)
		{
			New.Scar(Many.F, FX + 0.3 * I, FY, 250.0, Many.Px.data(), false, Box);
			Old.Scar(Few.F, FX + 0.3 * I, FY, 250.0, Few.Px.data(), false, Box);
		}
		double Dark = 255.0, DarkOld = 255.0;
		for (int J = 0; J < 96; ++J)
		{
			for (int K = 0; K < 96; ++K)
			{
				Dark = std::min(Dark, Many.Lit(K, J));
				DarkOld = std::min(DarkOld, Few.Lit(K, J));
			}
		}
		Check(Dark > 12.0 && DarkOld < 2.0, "twenty bombs on one spot leave earth, where the older ones left black");
	}

	std::printf("D. in two pictures\n");
	{
		double Apart = 0.0;
		for (int I = 0; I < 40; ++I)
		{
			const double X = FX + 37.0 * (I % 8), Y = FY + 41.0 * (I / 8);
			Sheet Fine(X, Y, 1.0, 96), Two(X, Y, 2.0, 48);
			New.Scar(Fine.F, X, Y, 500.0, Fine.Px.data(), false, Box);
			New.Scar(Two.F, X, Y, 500.0, Two.Px.data(), false, Box);
			const Hole A = HoleOf(Fine), C = HoleOf(Two);
			Apart = std::max(Apart, std::hypot(A.X - C.X, A.Y - C.Y));
		}
		Check(Apart < 1.5, "the same hole in the same place in a finer picture");
	}

	std::printf("E. its box\n");
	{
		int Outside = 0, Wrong = 0, Marked = 0;
		for (int I = 0; I < 120; ++I)
		{
			Sheet S(P.AimX, P.AimY, I % 2 ? 2.0 : 8.0, 40);
			const double Half = 0.5 * S.F.Step * S.F.W, X = P.AimX + Half * (-1.3 + 2.6 * ((I * 37) % 120) / 119.0), Y = P.AimY + Half * (-1.3 + 2.6 * ((I * 53) % 120) / 119.0);
			New.Scar(S.F, X, Y, 1000.0, S.Px.data(), true, Box);
			Wrong += Box[0] < 0 || Box[1] < 0 || Box[2] >= S.F.W || Box[3] >= S.F.H;
			for (int J = 0; J < S.F.H; ++J)
			{
				for (int K = 0; K < S.F.W; ++K)
				{
					const bool bChanged = S.Lit(K, J) != 100.0;
					Marked += bChanged;
					Outside += bChanged && (K < Box[0] || K > Box[2] || J < Box[1] || J > Box[3]);
				}
			}
		}
		Check(Outside == 0 && Wrong == 0 && Marked > 1000, "nothing changed outside the box it names, the box within the picture");
	}

	std::printf("F. what it costs\n");
	{
		Sheet S(P.AimX, P.AimY, 2.0, 600);
		double Best = 1.0e9;
		for (int Turn = 0; Turn < 5; ++Turn)
		{
			const auto From = std::chrono::steady_clock::now();
			for (int I = 0; I < 100; ++I)
			{
				New.Scar(S.F, P.AimX - 500.0 + 100.0 * (I % 10), P.AimY - 500.0 + 100.0 * (I / 10), 250.0, S.Px.data(), true, Box);
			}
			Best = std::min(Best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count() / 100.0);
		}
		std::fprintf(stderr, "  %.3f ms a bomb at 2 m a point\n", Best);
		Check(Best < 1.0, "a bomb's crater within a millisecond");
	}

	if (Argc > 3)
	{
		std::printf("G. the scene's side\n");
		const std::string Scene = Read((std::string(Argv[3]) + "/Battle/AirBattle.cpp").c_str());
		const size_t At = Scene.find("AAirBattle::PaintLand"), Set = Scene.find("P.bCraters = !FParse::Param(FCommandLine::Get(), TEXT(\"TheaterAirOldCraters\"));");
		Check(At != std::string::npos && Set != std::string::npos && Set > At, "PaintLand asks for craters as they are torn, unless -TheaterAirOldCraters");
	}
	std::printf("%s\n", Fails ? "FAILED" : "all passed");
	return Fails ? 1 : 0;
}
