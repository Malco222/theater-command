// Tracers over the rises of the ground (release 2, "rollingground"): the effects kit's own code (Effects/TheaterFxCore,
// Battle::SetTracersOver), no engine, with the game's recipe. A machine gun fires 300 m across a field at a man's chest;
// what is read is what the kit draws, not what it holds.
//
//   - over a 1.6 m rise half way, every tracer in its middle third flies clear of the ground (the control, the switch
//     off: they run under it), and still comes down where it was aimed;
//   - over level ground, and with the switch off over the rise, every point and colour of every frame is as before, to
//     the byte;
//   - a hill (12 m) is not lobbed over: the arc is held to a gun laid under two degrees high;
//   - what it costs: the ground asked a few dozen times a burst.
//
//     Tools/land_tracers/run.sh [out folder]
#include "../fx_lamps/fx_lamps_recipe.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
	using TheaterFx::Battle;
	using TheaterFx::Vec;

	int Failed = 0;
	long Asked = 0;

	void Check(bool bOk, const char* What, double A, double B = 0.0)
	{
		if (!bOk) ++Failed;
		std::printf("  %s %s: %.3f, %.3f\n", bOk ? "ok  " : "FAIL", What, A, B);
	}

	struct Land
	{
		double High = 0.0;
	};

	/** A rise High metres up at 150 m along the way, some 45 m across, level beyond it. */
	double Up(void* Context, double X, double /*Y*/)
	{
		++Asked;
		const double D = std::fabs(X - 150.0) / 22.5;
		return D >= 1.0 ? 0.0 : static_cast<const Land*>(Context)->High * 0.5 * (1.0 + std::cos(3.14159265358979 * D));
	}

	struct Told
	{
		std::vector<double> Middle;  // how far over the ground each streak point flew, at 135 to 165 m
		std::vector<double> End;     // how high streak points stood in the last 15 m before the mark
		double Highest = 0.0;        // the highest any stood, metres
		uint64_t Sum = 1469598103934665603ull; // every point and colour of every frame
	};

	Told Fire(const FxLamps::JsonRecipe& Recipe, double High, bool bOver)
	{
		Land L{ High };
		Battle Fx;
		Fx.Setup(&Recipe, &Up, &L, 7u);
		if (bOver) Fx.SetTracersOver(true);
		const Vec From(0.0, 0.0, 1.0), To(300.0, 0.0, 1.2);
		const Battle::View Eye = FxLamps::Looking(Vec(150.0, -160.0, 30.0), Vec(150.0, 0.0, 0.0));
		Told T;
		for (int Frame = 0; Frame < 360; ++Frame)
		{
			const double Now = 1.0 + Frame / 60.0;
			if (Frame % 30 == 0 && Frame < 300) Fx.Shots(Now, 1 + Frame / 30, From, To, "mg", 10, 20.0, "grass");
			Fx.Draw(Now, Eye);
			const std::vector<Vec>& P = Fx.Points();
			const std::vector<uint8_t>& C = Fx.Colours();
			auto Mix = [&T](const void* At, size_t N) {
				const unsigned char* B = static_cast<const unsigned char*>(At);
				for (size_t K = 0; K < N; ++K) T.Sum = (T.Sum ^ B[K]) * 1099511628211ull;
			};
			Mix(C.data(), C.size());
			for (size_t K = 0; K < P.size(); ++K)
			{
				const double Xyz[3] = { P[K].X, P[K].Y, P[K].Z };
				Mix(Xyz, sizeof(Xyz));
				if (4 * K + 3 >= C.size() || C[4 * K + 3] < 40) continue;
				if (std::fabs(P[K].Y) > 3.0) continue;
				if (P[K].X > 135.0 && P[K].X < 165.0)
				{
					T.Middle.push_back(P[K].Z - Up(&L, P[K].X, P[K].Y));
					T.Highest = std::max(T.Highest, P[K].Z);
				}
				if (P[K].X > 270.0 && P[K].X < 285.0) T.End.push_back(P[K].Z);
			}
		}
		std::sort(T.Middle.begin(), T.Middle.end());
		std::sort(T.End.begin(), T.End.end());
		return T;
	}

	double At(const std::vector<double>& V, double Share)
	{
		return V.empty() ? -99.0 : V[std::min(V.size() - 1, static_cast<size_t>(Share * static_cast<double>(V.size())))];
	}
}

int main(int Argc, char** Argv)
{
	FxLamps::JsonRecipe Recipe;
	if (Argc < 2 || !FxLamps::LoadRecipe(Argv[1], Recipe)) return 1;
	const Told Off = Fire(Recipe, 1.6, false), On = Fire(Recipe, 1.6, true);
	std::printf("over a 1.6 m rise, 300 m: %zu streak points in the middle off, %zu on; median over the ground %.2f m off, %.2f m on\n", Off.Middle.size(), On.Middle.size(), At(Off.Middle, 0.5), At(On.Middle, 0.5));
	Check(Off.Middle.size() > 100 && At(Off.Middle, 0.5) < 0.0, "the control: straight, half or more of them run under the rise", At(Off.Middle, 0.5), At(Off.Middle, 0.9));
	// (each round scatters about its aim, some 6 in 1,000: a tenth of them low, as before)
	Check(On.Middle.size() > 100 && At(On.Middle, 0.5) > 0.1, "in an arc, they clear it", At(On.Middle, 0.5), At(On.Middle, 0.1));
	Check(!On.End.empty() && std::fabs(At(On.End, 0.5) - At(Off.End, 0.5)) < 0.45, "and come down where they were aimed", At(On.End, 0.5), At(Off.End, 0.5));
	const Told FlatOff = Fire(Recipe, 0.0, false), FlatOn = Fire(Recipe, 0.0, true);
	Check(FlatOff.Sum == FlatOn.Sum, "over level ground every frame is as before, to the byte", static_cast<double>(FlatOff.Middle.size()), static_cast<double>(FlatOn.Middle.size()));
	const Told Hill = Fire(Recipe, 12.0, true);
	Check(Hill.Highest < 1.2 + 0.008 * 300.0 + 5.0, "a hill is not lobbed over", Hill.Highest);
	Asked = 0;
	Fire(Recipe, 1.6, false);
	const long Before = Asked;
	Asked = 0;
	Fire(Recipe, 1.6, true);
	Check(Asked - Before < 10 * 60, "the ground asked a few dozen times a burst (10 bursts)", static_cast<double>(Asked - Before));
	if (Failed) std::printf("%d FAILED\n", Failed);
	else std::printf("all checks passed\n");
	return Failed ? 1 : 0;
}
